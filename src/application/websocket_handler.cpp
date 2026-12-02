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
 #include <lib3270/session.h>
 #include <udjat/tools/threadpool.h>
 
 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	int Application::ws_connect(struct mg_connection *conn, Application *app) {
		return Session::start(conn);
	}

	void Application::ws_ready(struct mg_connection *conn, Application *app) {
		app->exec(conn,[](Session &session, Response &response){

			auto tn3270 = session.lib3270_session();
			response["event"] = "ready";
			response["rows"] = lib3270_get_height(tn3270);
			response["cols"] = lib3270_get_width(tn3270);
			response["message"] = lib3270_get_program_message_as_string(tn3270);
			response["name"] = lib3270_get_termname(tn3270);
			response["host"] = lib3270_get_url(tn3270);

			ThreadPool::getInstance().push([&session](){
				session.ready();
			});

		});
	}

	int Application::ws_data(struct mg_connection *conn, int bits, char *data, size_t len, Application *app){

		return app->exec(conn,[bits,data,len](Session &session, Response &response){

			switch(bits & 0x0F) {
				case MG_WEBSOCKET_OPCODE_CONTINUATION:
					break;

				case MG_WEBSOCKET_OPCODE_TEXT:
					{
						std::string str{data,len};
						debug("Websocket data: ",str);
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
					return 1;
			}
			return 0;

		});
	}

	void Application::ws_close(struct mg_connection *conn, Application *app) {
		Session::stop(conn);
	}
}