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

 #define LOG_DOMAIN "session"

 #include <config.h>
 #include <udjat/defs.h>
 #include <application.h>
 #include <session.h>
 #include <udjat/tools/logger.h>
 #include <udjat/tools/http/status.h>
 #include <udjat/tools/http/statuscodes.h>
 #include <udjat/tools/http/method.h>
 #include <udjat/tools/http/exception.h>
 #include <udjat/tools/response.h>
 #include <civetweb.h>

// using namespace std;
 using namespace Udjat;

 namespace pw3270d {

	// Method	Path					Role
	// POST		/pw3270/session			create, return UUID
	// GET		/pw3270/session/{uuid}	status / screen metadata
	// DELETE	/pw3270/session/{uuid}	destroy
	// WS		/pw3270/ws/{uuid}		attach the live terminal
	int Application::session_handler(struct mg_connection *conn, Application *app) {

		return app->exec(conn,[](struct mg_connection *conn,const struct mg_request_info *info) -> HTTP::StatusCode {

			switch(HTTP::MethodFactory(info->request_method)) {

			case HTTP::Get:		// /pw3270/session/{uuid} — status / screen metadata
				throw HTTP::Exception{HTTP::NotImplemented};

			case HTTP::Post:	// /pw3270/session — create, return UUID
				{
					auto session = Session::find();
					Response response;
					response["uuid"] = session->id();
					Logger::String{info->remote_addr," created session ",response["uuid"].c_str()}.trace();
					return send(HTTP::Created,conn,response);
				}
				break;

			case HTTP::Delete:	// /pw3270/session/{uuid} — destroy
				throw HTTP::Exception{HTTP::NotImplemented};

			case HTTP::Head:
			case HTTP::Put:
			case HTTP::Connect:
			case HTTP::Options:
			case HTTP::Trace:
			case HTTP::Patch:
			case HTTP::UnknownMethod:
			case HTTP::MethodCount:
				throw HTTP::Exception{HTTP::MethodNotAllowed};

			default:
				throw HTTP::Exception{HTTP::MethodNotAllowed};

			}

			return HTTP::Ok;

		});
	}

 }
