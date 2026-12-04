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
 #include <lib3270/screen.h>
 #include <udjat/tools/configuration.h>
 
 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	int Session::check_policy(H3270 *hSession, const char *name, int default_value) {
		return Config::Value<int>{"policy",name,default_value};
	}

	void Session::update_viewsize(H3270 *h3270, unsigned short rows, unsigned short cols) {

		debug("Viewsize changed");

		exec(h3270,[rows,cols](Udjat::Response &response){

			response["event"] = "viewsize";
			response["rows"] = rows;			
			response["cols"] = cols;

		});

	}

	void Session::update_screen(H3270 *h3270, const lib3270_screen_contents *contents) {

		debug("Screen updated");

		exec(h3270,[contents](Udjat::Response &response){

			response["event"] = "screen_update";
			response["row"] = contents->row;
			response["col"] = contents->col;
			response["char"] = contents->asc;
			response["blink"] = (contents->attr & LIB3270_ATTR_BLINK) ? true : false;
			response["intensify"] = (contents->attr & LIB3270_ATTR_INTENSIFY) ? true : false;
			response["underline"] = (contents->attr & LIB3270_ATTR_UNDERLINE) ? true : false;
			response["invert"] = (contents->attr & LIB3270_ATTR_INVERT) ? true : false;
			response["background_intensity"] = (contents->attr & LIB3270_ATTR_BACKGROUND_INTENSITY) ? true : false;
			response["foreground"] = (int) (contents->attr & 0x0F);
			response["background"] = (int) ((contents->attr & 0xF0) >> 4);
			response["selected"] = (contents->attr & LIB3270_ATTR_SELECTED) ? true : false;
			response["field"] = (contents->attr & LIB3270_ATTR_FIELD) ? true : false;

		});
		
	}

	void Session::cursor_move(H3270 *h3270, unsigned short row, unsigned short col) {

		debug("Cursor moved");

		exec(h3270,[row,col](Udjat::Response &response){

			response["event"] = "cursor_move";
			response["row"] = row;
			response["col"] = col;

		});

	}

 }