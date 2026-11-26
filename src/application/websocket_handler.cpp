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

 using namespace Udjat;

 namespace pw3270d {

	int Application::ws_connect(struct mg_connection *conn, Application *app) {
		return Session::start(conn);
	}

	void Application::ws_ready(struct mg_connection *conn, Application *app) {

		const struct mg_request_info *request_info = mg_get_request_info(conn);
		Logger::String{
				request_info->remote_addr," ",
				request_info->local_uri," Client is ready",
		}.info();

 		const char *hello = "connected";
    	mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_TEXT, hello, strlen(hello));

	}

	int Application::ws_data(struct mg_connection *conn, int bits, char *data, size_t len, Application *app){

		if ((bits & 0x0F) == MG_WEBSOCKET_OPCODE_TEXT) {
			mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_TEXT, data, len); /* echo */
		}
		return 1; /* 1 keeps the connection open, 0 closes it */

	}

	void Application::ws_close(struct mg_connection *conn, Application *app) {
		Session::stop(conn);
		// const struct mg_request_info *request_info = mg_get_request_info(conn);
		// Logger::String{
		// 		request_info->remote_addr," ",
		// 		request_info->local_uri," Client disconnected",
		// }.info();	
	}
}