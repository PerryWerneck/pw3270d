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

 #define LOG_DOMAIN "websocket"

 #include <config.h>
 #include <udjat/defs.h>
 #include <application.h>
 #include <session.h>
 #include <udjat/tools/logger.h>
 #include <civetweb.h>
 #include <string>
 #include <udjat/tools/configuration.h>
 #include <sstream>
 #include <udjat/tools/http/status.h>
 #include <stdexcept>
 #include <udjat/tools/response.h>
 #include <udjat/tools/request.h>
 #include <lib3270/screen.h>
 #include <lib3270/properties.h>
 #include <udjat/tools/threadpool.h>
 #include <udjat/tools/memory.h>
 #include <udjat/tools/intl.h>
 #include <udjat/tools/threadpool.h>
 
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wunused-function"
 #include <json.h>
 #pragma GCC diagnostic pop

 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	int Application::ws_connect(struct mg_connection *conn, Application *app) {
		return Session::find(conn)->start();
	}

	void Application::ws_ready(struct mg_connection *conn, Application *app) {
		app->exec(conn,[](shared_ptr<Session> session, Response &response){

			auto tn3270 = session->lib3270_session();
			response["event"] = "ready";
			response["rows"] = lib3270_screen_get_height(tn3270);
			response["cols"] = lib3270_screen_get_width(tn3270);
			response["message"] = lib3270_get_program_message_as_string(tn3270);
			ThreadPool::getInstance().push([session](){
				session->ready();
			});

		});
	}

	static void json_to_variant(Udjat::Variant &variant, json_object *obj) noexcept {
		if(!obj) {
			return;
		}
		enum json_type type = json_object_get_type(obj);
		switch(type) {
			case json_type_null:
				variant.clear(Udjat::Variant{Udjat::Variant::Undefined});
				break;

			case json_type_boolean:
				variant = (json_object_get_boolean(obj) != 0 ? true : false);
				break;

			case json_type_double:
				variant = json_object_get_double(obj);
				break;

			case json_type_int:
				variant = json_object_get_int(obj);
				break;

			case json_type_string:
				variant = json_object_get_string(obj);
				break;

			case json_type_array:
				{
					size_t len = json_object_array_length(obj);
					variant.clear(Udjat::Variant{Udjat::Variant::Array});
					for(size_t i=0; i<len; i++) {
						json_to_variant(variant[i],json_object_array_get_idx(obj,i));
					}
				}
				break;

			case json_type_object:
				{
					variant.clear(Udjat::Variant::ValueMap);
					json_object_object_foreach(obj,key,value){
						json_to_variant(variant[(const char *) key],value);
					}
				}
				break;
		}
	}

	int Application::ws_data(struct mg_connection *conn, int bits, char *data, size_t len, Application *app){

		try {

			switch(bits & 0x0F) {
				case MG_WEBSOCKET_OPCODE_CONTINUATION:
					break;

				case MG_WEBSOCKET_OPCODE_TEXT:
					{
						Udjat::Request request;

						{
							auto tok = make_handle<json_tokener>(json_tokener_new(),json_tokener_free);
							if(!tok.get()) {
								throw runtime_error(_("Unable to create JSON tokener"));
							}
							std::shared_ptr<json_object> obj = make_handle<json_object>(json_tokener_parse_ex(tok.get(), data, len), json_object_put);

							enum json_tokener_error jerr = json_tokener_get_error(tok.get());

							if (jerr != json_tokener_success) {
								throw runtime_error(String{"JSON parse error: ",json_tokener_error_desc(jerr)});
							}

							json_to_variant(request,obj.get());
						}

						auto session = Session::find(conn);

						ThreadPool::getInstance().push([session,request](){
							session->process(request);
						});

					}
					break;

				case MG_WEBSOCKET_OPCODE_BINARY:
					break;

				case MG_WEBSOCKET_OPCODE_CONNECTION_CLOSE:
					break;

				case MG_WEBSOCKET_OPCODE_PING:
					break;

				case MG_WEBSOCKET_OPCODE_PONG:
					break;
 
				default:
					Logger::String{"Unexpected opcode '",((int) (bits & 0x0F)),"'"}.warning();

			}

		} catch(const std::exception &e) {

			HTTP::Status status{e,MimeType::json};
			status.timestamp.expiration = 0;

			Logger::String{
				mg_get_request_info(conn)->remote_addr," ",status.c_str()
			}.error();

			// Serialize error.
			stringstream stream;
			status.serialize(stream);

			string text = stream.str();
			mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_TEXT, text.c_str(), text.size());

		}

		return 1;

	}

	void Application::ws_close(struct mg_connection *conn, Application *app) {
		const struct mg_request_info *request_info = mg_get_request_info(conn);
		Logger::String{
				request_info->remote_addr," ",
				request_info->local_uri," Closing session"
		}.info();
		Session::find(conn)->stop();
	}
}