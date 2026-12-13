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
 
 #include <session.h>
 #include <udjat/tools/response.h>
 #include <udjat/tools/request.h>
 #include <udjat/tools/variant.h>
 #include <sstream>
 #include <lib3270/screen.h>

 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

// altKey: 0
// code: ""
// ctrlKey: 0
// event: "keypress"
// key: "a"
// location: 0
// metaKey: 0
// repeat: 0
// shiftKey: 0

	struct KeyboardEvent {
		bool alt;
		bool ctrl;
		bool meta;
		bool shift;
		const char *key;
		
		KeyboardEvent(const Variant &v) : 
			alt{v["altKey"].as_bool()},
			ctrl{v["ctrlKey"].as_bool()},
			meta{v["metaKey"].as_bool()},
			shift{v["shiftKey"].as_bool()},
			key{v["key"].c_str()} {
		}

	};

	void Session::process(const Udjat::Request &request) noexcept {

		lock_guard<recursive_mutex> lock(guard);
		activity = time(0);

		try {

			const char *event = request["event"].c_str();
			debug("Processing event '",event,"' for session ",id().c_str());

			if(!strcasecmp(event,"display")) {

				lib3270_screen_display(tn3270);

			} else if(!strcasecmp(event,"keydown")) {

				debug(event,":\n",request.to_yaml().c_str());

			} else if(!strcasecmp(event,"keyup")) {

				debug(event,":\n",request.to_yaml().c_str());

			} else if(!strcasecmp(event,"keypress")) {

				KeyboardEvent kbd{request};

				debug(event,":\n",request.to_yaml().c_str());

				if(!(kbd.alt||kbd.ctrl||kbd.key||kbd.meta)) {
					debug("---------------> ",kbd.key);
				}

			} else {
				Logger::String{
					"Unknown event '",event,"' for session ",id().c_str(),"\n",request.to_yaml().c_str()
				}.warning();
			}

		} catch(const std::exception &e) {

			if(conn) {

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

			} else {

				Logger::String{
						"Exception while processing request for session ",id().c_str(),": ",e.what()
				}.error();

			}
		}

	}

 }
