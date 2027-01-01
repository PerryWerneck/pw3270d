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
 #include <lib3270/properties.h>
 #include <lib3270/host.h>
 #include <udjat/tools/configuration.h>
 #include <udjat/tools/intl.h>
 #include <session.h>
 #include <string>
 #include <sstream>
 #include <udjat/tools/response.h>
 #include <udjat/tools/service.h>
 #include <civetweb.h>
 #include <glibmm.h>
 #include <glibmm/main.h>
 #include <udjat/tools/threadpool.h>
 #include <udjat/tools/logger.h>
 #include <memory>
 #include <list>

 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	class Session::Controller : private Udjat::Service {
	private:
		Controller() : Udjat::Service{"tn3270"} {

		}

		std::list<std::shared_ptr<Session>> sessions;

	public:

		static Controller & getInstance() {
			static Controller instance;
			return instance;
		}

		~Controller() {

		}

		void push_back(std::shared_ptr<Session> session) {
			sessions.push_back(session);
		}

		inline std::list<std::shared_ptr<Session>>::iterator begin() {
			return sessions.begin();
		}

		inline std::list<std::shared_ptr<Session>>::iterator end() {
			return sessions.end();
		}

		inline void remove(Session *session) {
			sessions.remove_if([session](std::shared_ptr<Session> ses){
				return ses.get() == session;
			});
		}

		void start() override {

		}

		void stop() override {
			sessions.clear();
		}

	};

	void Session::initialize() {
		Controller::getInstance();
	}

	Session::Session(struct mg_connection *c) : conn{c} {

		tn3270 = lib3270_session_new(
			Config::Value<string>{"tn3270-session","model","2"}.c_str(),
			1,
			"UTF-8",
			Config::Value<string>{"tn3270-session","host-charset","bracket"}.c_str()
		);

		lib3270_session_set_userdata(tn3270,this);

		lib3270_host_set_url(
			tn3270,
			Config::Value<String>{"tn3270-session","url","${LIB3270_DEFAULT_HOST}"}.expand().c_str()
		);

		lib3270_session_callbacks *cbk = lib3270_session_callbacks_get(tn3270,STRINGIZE_VALUE_OF(LIB3270_REVISION),sizeof(lib3270_session_callbacks));
		if(!cbk) {
			throw runtime_error(_("Unable to get lib3270 session callbacks"));
		}
	
#ifdef DEBUG
		lib3270_screen_display_pattern(tn3270);
#endif // DEBUG

		cbk->update_viewsize = Session::update_viewsize;
		cbk->screen_update = Session::update_screen;
		cbk->check_policy = Session::check_policy;
		cbk->cursor_move = Session::cursor_move;
		cbk->screen_erase = Session::erase;
		cbk->program_message = Session::update_program_message;
		cbk->session_active_state = Session::update_active_state;
		cbk->control_unit_state = Session::control_unit_state;
		cbk->session_ownership_state = Session::session_ownership_state;
		cbk->luname = Session::luname;
		cbk->script_state = Session::script_state;

		uuid_generate(uuid);

	}

	Session::~Session() {
		lock_guard<recursive_mutex> lock(guard);
		lib3270_session_free(tn3270);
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

	std::shared_ptr<Session> Session::find(struct mg_connection *conn) {

		if(conn) {

			// Have connection.
			const struct mg_request_info *request_info = mg_get_request_info(conn);

			// Search by connection
			for(auto session : Controller::getInstance()) {
				if(session->conn == conn) {
					session->activity = time(0);
					return session;
				}
			}

			// Search by UUID
			{
				uuid_t uuid;
				const char *ptr = strrchr(request_info->local_uri,'/');
				if(!ptr) {
					Logger::String message{
							request_info->remote_addr," ",
							request_info->local_uri," invalid URL",
					};
					message.error();
					throw system_error(EINVAL,system_category(),message);
				}

				debug("Session id: '",ptr+1,"'");

				if(uuid_parse(ptr+1,uuid)) {
					Logger::String message{
							request_info->remote_addr," ",
							request_info->local_uri," invalid ID",
					};
					message.error();
					throw system_error(EINVAL,system_category(),message);
				}

				for(auto session : Controller::getInstance()) {
					if(uuid_compare(uuid,session->uuid) == 0) {

						// TODO: Check authentication token.


						session->conn = conn;
						session->activity = time(0);
						return session;
					}

				}

			}

		}

		// Create a new connection
		// make_shared cannot call a private constructor; Session::find can.
		auto session = shared_ptr<Session>(new Session(conn));
		Controller::getInstance().push_back(session);

		return session;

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

		//debug("Sending ",text.size()," bytes to session ",id().c_str());
		const struct mg_request_info *request_info = mg_get_request_info(conn);
		const char *ptr = text.c_str();
		size_t len = text.size();

		mg_lock_connection(conn);
		while(len) {
			auto rc = mg_websocket_write(
				conn, 
				MG_WEBSOCKET_OPCODE_TEXT, 
				ptr, 
				len
			);
			if(rc < 0) {
				Logger::String{
					request_info->remote_addr," ",request_info->local_uri,": Error sending websocket data"
				}.error();
				stop();
				break;
			} else if(rc == 0) {
				Logger::String{
					request_info->remote_addr," ",request_info->local_uri,": Connection closed"
				}.error();
				stop();
				break;
			} else {
				len -= rc;
				ptr += rc;
			}
		}
		mg_unlock_connection(conn);

	}

	void Session::ready() noexcept {

		lock_guard<recursive_mutex> lock(guard);
		lib3270_session_connect(tn3270,Config::Value<int>{"tn3270-session","connect-timeout",60}.get());
	}

	int Session::start() noexcept {

		return 0;
	}

	gboolean Session::cleanup(Session *session) {
		if(lib3270_get_task_count(session->tn3270))
			return G_SOURCE_CONTINUE;
		Controller::getInstance().remove(session);
		return G_SOURCE_REMOVE;
	}

	int Session::stop() noexcept {
		lock_guard<recursive_mutex> lock(guard);

		// Reset callback table ...
		lib3270_session_callbacks_reset(tn3270);

		// ... disconnect session ...
		lib3270_session_disconnect(tn3270);

		// ... clear UUID to avoid reuse ...
		uuid_clear(uuid);
		
		g_idle_add((GSourceFunc) cleanup, this);
		return 0;
	}

 }