/* SPDX-License-Identifier: LGPL-3.0-or-later */

/*
 * Copyright (C) 2026 Perry Werneck <perry.werneck@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published
 * by the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

 #include <config.h>
 #include <udjat/defs.h>
 #include <uuid/uuid.h>
 #include <udjat/tools/singleton.h>
 #include <lib3270/session.h>
 #include <lib3270/callbacks.h>
 #include <lib3270/screen.h>
 #include <lib3270/host.h>
 #include <lib3270/properties.h>
 #include <udjat/tools/configuration.h>
 #include <udjat/tools/intl.h>
 #include <session.h>
 #include <string>
 #include <sstream>
 #include <udjat/tools/response.h>
 #include <civetweb.h>
 #include <glibmm.h>
 #include <glibmm/main.h>
 #include <udjat/tools/threadpool.h>
 #include <udjat/tools/logger.h>

 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	static Udjat::Singleton::Container<Session> & sessions() {
		static Udjat::Singleton::Container<Session> instance;
		return instance;
	};

	Session::Session() {

		tn3270 = lib3270_session_new(
			Config::Value<string>{"tn3270-session","model","2"}.c_str(),
			1,
			"UTF-8",
			Config::Value<string>{"tn3270-session","host-charset","bracket"}.c_str()
		);

		lib3270_session_set_userdata(tn3270,this);

		lib3270_host_set_url(
			tn3270,
			Config::Value<string>{"tn3270-session","url",""}.c_str()
		);

		lib3270_session_callbacks *cbk = lib3270_get_session_callbacks(tn3270,STRINGIZE_VALUE_OF(LIB3270_REVISION),sizeof(lib3270_session_callbacks));
		if(!cbk) {
			throw runtime_error(_("Unable to get lib3270 session callbacks"));
		}
	
#ifdef DEBUG
		lib3270_screen_load_pattern(tn3270);
#endif // DEBUG

		cbk->update_viewsize = Session::update_viewsize;
		cbk->screen_update = Session::update_screen;
		cbk->check_policy = Session::check_policy;
		cbk->cursor_move = Session::cursor_move;
		cbk->screen_erase = Session::erase;
		cbk->program_message_update = Session::update_program_message;

		uuid_generate(uuid);

		sessions().push_back(this);

		debug("Created session ",id().c_str(),"( Session count is ",sessions().size(),")");
	}

	Session::~Session() {
		lock_guard<recursive_mutex> lock(guard);
		lib3270_session_free(tn3270);
		sessions().remove(this);
		debug("Destroyed session ",id().c_str(),"( Session count is ",sessions().size(),")");
	}

	Udjat::String Session::id() const {
		char str[UUID_STR_LEN];
		uuid_unparse(uuid, str);
		return str;
	}

	bool Session::operator==(const char *id) const {

		uuid_t uuid;
		
		if(uuid_parse(id,uuid)) {
			throw invalid_argument(id);
		}

		return uuid_compare(uuid,this->uuid) == 0;

	}

	Session & Session::find(const struct mg_connection *conn) {
		for(auto session : sessions()) {
			if(session->conn == conn) {
				session->activity = time(0);
				return *session;
			}

		}
		throw runtime_error(_("Unable to find an active session for this connection"));
	}

	int Session::start(mg_connection *conn) {
		const struct mg_request_info *request_info = mg_get_request_info(conn);

		uuid_t uuid;
		{
			const char *ptr = strrchr(request_info->local_uri,'/');
			if(!ptr) {
				Logger::String{
						request_info->remote_addr," ",
						request_info->local_uri," invalid URL",
				}.error();
				return EINVAL;
			}

			debug("Session id: '",ptr+1,"'");

			if(uuid_parse(ptr+1,uuid)) {
				Logger::String{
						request_info->remote_addr," ",
						request_info->local_uri," invalid ID",
				}.error();
				return EINVAL;
			}
		}

		debug("Session count: ",sessions().size());

		for(auto session : sessions()) {

			debug("Checking session '",session->id().c_str(),"'");

			if(uuid_compare(uuid,session->uuid) == 0) {
				if(session->conn) {
					Logger::String{
							request_info->remote_addr," ",
							request_info->local_uri," Session is in use",
					}.error();
					return EBUSY;
				}

				session->conn = conn;
				uuid_copy(session->uuid,uuid);

				Logger::String{
						request_info->remote_addr," ",
						request_info->local_uri," Starting session",
				}.info();

				return 0;
			}

		}

		Logger::String{
				request_info->remote_addr," ",
				request_info->local_uri," Cant find session",
		}.error();

		 return ENOENT; // 0 accepts the handshake, non-zero rejects it.

	}

	void Session::stop(mg_connection *conn) {

		const struct mg_request_info *request_info = mg_get_request_info(conn);

		auto &ses = sessions();
		for(auto session : ses) {

			if(session->conn == conn) {
				Logger::String{
						request_info->remote_addr," ",
						request_info->local_uri,
						" Closing session",
				}.info();
				delete session;
				return;
			}

		}

		Logger::String{
				request_info->remote_addr," ",
				request_info->local_uri," Cant find session",
		}.warning();
	}

	void Session::exec(H3270 *h3270, const std::function<void(Session &session, Udjat::Response &response)> &callback) noexcept {
		Session *session = static_cast<Session *>(lib3270_session_get_userdata(h3270));
		if(session && session->conn) {
			session->exec(callback);
			return;
		}
	}

	void Session::exec(H3270 *h3270, const std::function<void(Udjat::Response &response)> &callback) noexcept {
		Session *session = static_cast<Session *>(lib3270_session_get_userdata(h3270));
		if(session && session->conn) {
			session->exec(callback);
		}
	}

	void Session::exec(const std::function<void(Udjat::Response &response)> &callback) noexcept {
	
		activity = time(0);
		stringstream stream;

		lock_guard<recursive_mutex> lock(guard);
		try {

			Response response;
			callback(response);
			response.serialize(stream);

		} catch(const std::exception &e) {

			const struct mg_request_info *request_info = mg_get_request_info(conn);

			Logger::String{
				request_info->remote_addr," ",request_info->local_uri," ",e.what()
			}.error();

			HTTP::Status status{e,MimeType::json};
			status.timestamp.expiration = 0;
			status.serialize(stream);

		}

		send(stream.str());

	}

	void Session::exec(const std::function<void(Session &session, Udjat::Response &response)> &callback) noexcept {
	
		stringstream stream;
		activity = time(0);
			
		lock_guard<recursive_mutex> lock(guard);
		try {

			Response response;
			callback(*this, response);
			response.serialize(stream);

		} catch(const std::exception &e) {

			const struct mg_request_info *request_info = mg_get_request_info(conn);

			Logger::String{
				request_info->remote_addr," ",request_info->local_uri," Exception: ",e.what()
			}.error();

			HTTP::Status status{e,MimeType::json};
			status.timestamp.expiration = 0;
			status.serialize(stream);

		}

		send(stream.str());

	}

	void Session::send(const std::string &text) noexcept {

		auto conn = this->conn;
		ThreadPool::getInstance().push([conn,text](){

			//debug("Sending ",text.size()," bytes to session ",id().c_str());
			auto rc = mg_websocket_write(
				conn, 
				MG_WEBSOCKET_OPCODE_TEXT, 
				text.c_str(), 
				text.size()
			);

			// FIX-ME: Handle return code on rc.

		});

	}

	void Session::ready() noexcept {

		lock_guard<recursive_mutex> lock(guard);
		lib3270_session_connect(tn3270,Config::Value<int>{"tn3270-session","connect-timeout",60}.get());
	}

 }