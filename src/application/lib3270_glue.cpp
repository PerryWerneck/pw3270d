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
#include <lib3270.h>
#include <lib3270/screen.h>
#include <lib3270/colors.h>
#include <lib3270/oia.h>
#include <lib3270/actions.h>
#include <udjat/tools/configuration.h>

using namespace Udjat;
using namespace std;

namespace pw3270d {

	static const char *color_names[lib3270_color_count] = {
		"black",		 // lib3270_color_neutral_black
		"blue",			 // lib3270_color_blue
		"red",			 // lib3270_color_red
		"pink",			 // lib3270_color_pink
		"green",		 // lib3270_color_green
		"turquoise",	 // lib3270_color_turquoise
		"yellow",		 // lib3270_color_yellow
		"white",		 // lib3270_color_neutral_white
		"black",		 // lib3270_color_black
		"navy",			 // lib3270_color_deep_blue
		"orange",		 // lib3270_color_orange
		"purple",		 // lib3270_color_purple
		"darkgreen",	 // lib3270_color_dark_green
		"darkturquoise", // lib3270_color_dark_turquoise
		"grey",			 // lib3270_color_grey
		"white",		 // lib3270_color_white

		"dimgrey",		   // lib3270_color_intensity_neutral_black
		"lightblue",	   // lib3270_color_intensity_blue
		"orangered",	   // lib3270_color_intensity_red
		"lightpink",	   // lib3270_color_intensity_pink
		"lightgreen",	   // lib3270_color_intensity_green
		"mediumturquoise", // lib3270_color_intensity_turquoise
		"lightyellow",	   // lib3270_color_intensity_yellow
		"whitesmoke",	   // lib3270_color_intensity_neutral_white
		"dimgrey",		   // lib3270_color_intensity_black
		"mediumblue",	   // lib3270_color_intensity_deep_blue
		"darkorange",	   // lib3270_color_intensity_orange
		"mediumpurple",	   // lib3270_color_intensity_purple
		"palegreen",	   // lib3270_color_intensity_pale_green
		"paleturquoise",   // lib3270_color_intensity_pale_turquoise
		"lightgrey",	   // lib3270_color_intensity_grey
		"white",		   // lib3270_color_intensity_white

		// Fields
		"green", // lib3270_color_field_default
		"red",	 // lib3270_color_field_intensified
		"cyan",	 // lib3270_color_field_protected
		"white", // lib3270_color_field_protected_intensified

		// OIA
		"green", // lib3270_color_program_message

		// Selection
		"dimgrey", // lib3270_color_selected_background
	};

	int Session::check_policy(H3270 *hSession, const char *name, int default_value) {
		return Config::Value<int>{"policy", name, default_value};
	}

	void Session::update_viewsize(H3270 *h3270, unsigned short rows, unsigned short cols) {

		debug("Viewsize changed");

		exec(h3270, [rows, cols](Udjat::Response &response)
			 {
				 response["event"] = "viewsize";
				 response["rows"] = rows;
				 response["cols"] = cols;
			 });
	}

	static int load_screen_contents(H3270 *, const lib3270_screen_contents *contents, Udjat::Response *rsp) {
		Udjat::Response &response = *rsp;		
		response["char"] = contents->asc;
		response["blink"] = (contents->attr & LIB3270_ATTR_BLINK) ? true : false;
		response["underline"] = (contents->attr & LIB3270_ATTR_UNDERLINE) ? true : false;
		response["foreground"] = color_names[lib3270_color_foreground(contents->attr)];
		response["background"] = color_names[lib3270_color_background(contents->attr)];
		return 0;
	}

	void Session::update_screen(H3270 *h3270, const lib3270_screen_contents *contents) {

//		debug("Screen updated at ", contents->row, ",", contents->col);

		exec(h3270, [contents](Udjat::Response &response) {
			response["event"] = "screen_update";
			response["row"] = contents->row;
			response["col"] = contents->col;
			load_screen_contents(NULL,contents,&response);
			// response["char"] = contents->asc;
			// response["blink"] = (contents->attr & LIB3270_ATTR_BLINK) ? true : false;
			// response["underline"] = (contents->attr & LIB3270_ATTR_UNDERLINE) ? true : false;
			// response["foreground"] = color_names[lib3270_color_foreground(contents->attr)];
			// response["background"] = color_names[lib3270_color_background(contents->attr)];
		});
	}

	void Session::cursor_move(H3270 *h3270, unsigned int baddr, unsigned char, unsigned short row, unsigned short col) {

		debug("Cursor moved");
		exec(h3270, [h3270, row, col, baddr](Udjat::Response &response) {
			lib3270_screen_enumerate_char(
				h3270,
				baddr,baddr+1,
				(int(*)(H3270 *, const lib3270_screen_contents *, void *)) load_screen_contents,
				&response
			);
			response["event"] = "cursor_move";
			response["row"] = row;
			response["col"] = col;

		});

	}

	void Session::erase(H3270 *h3270) {

		debug("Erase");
		exec(h3270, [](Udjat::Response &response) {
			response["event"] = "erase"; 
		});

	}

	void Session::update_program_message(H3270 *h3270, LIB3270_MESSAGE id, const char *message) {

		debug("Program message changes to '", message, "'");
		exec(h3270, [message](Udjat::Response &response) {
			response["event"] = "program_message";
			response["message"] = message; 
		});

	}

	void Session::update_active_state(H3270 *h3270, unsigned char on, const char *symbol) {

		debug("Active state changes to '", symbol, "'");
		exec(h3270, [symbol, on](Udjat::Response &response) {
			response["event"] = "active_state";
			response["active"] = (bool) on;
			response["symbol"] = (on ? "4" : "\u00A0"); 
		});

	}

	void Session::control_unit_state(H3270 *h3270, unsigned char on, const char *symbol) {

		debug("Control unit state changes to '", symbol, "'");
		exec(h3270, [symbol, on](Udjat::Response &response) {
			response["event"] = "control_unit_state";
			response["active"] = (bool) on;
			response["symbol"] = symbol; 
		});

	}

	void Session::session_ownership_state(H3270 *h3270, const LIB3270_CSTATE cstate, const char *symbol) {

		debug("Session ownership state changes to '", symbol, "'");
		exec(h3270, [symbol, cstate](Udjat::Response &response) {
			response["event"] = "session_ownership_state";
			response["state"] = (int) cstate;
			response["symbol"] = symbol; 
		});

	}

	void Session::luname(H3270 *h3270, const char *name) {

		debug("Session luname changes to '", name, "'");
		exec(h3270, [name](Udjat::Response &response) {
			response["event"] = "luname";
			response["name"] = name; 
		});

	}

	void Session::action(const char *name, const char *arg) {

		int rc = lib3270_action_activate_by_name(tn3270,name,arg);
		if(!rc) {
			return;
		}
		Logger::String{"Action '",name,"' with arguments '",arg,"' failed with '",strerror(rc),"' (rc=",rc,")"}.error();

	}


}