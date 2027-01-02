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
#include <lib3270/session.h>
#include <lib3270/actions.h>
#include <udjat/tools/configuration.h>

using namespace Udjat;
using namespace std;

namespace pw3270d {

	static const char * color_name(int index)  {

		static String theme{
			"theme-",
			Config::Value<string>{"tn3270-session","theme-name","default"}.c_str()
		};

		static Config::Value<string> color_names[lib3270_color_count] = {
			{theme.c_str(),"neutral-black","black"},					// lib3270_color_neutral_black
			{theme.c_str(),"blue","blue"},			 					// lib3270_color_blue
			{theme.c_str(),"red","red"},			 					// lib3270_color_red
			{theme.c_str(),"pink","pink"},			 					// lib3270_color_pink
			{theme.c_str(),"green","green"},		 					// lib3270_color_green
			{theme.c_str(),"turquoise","turquoise"},					// lib3270_color_turquoise
			{theme.c_str(),"yellow","yellow"},		 					// lib3270_color_yellow
			{theme.c_str(),"neutral-white","white"},					// lib3270_color_neutral_white
			{theme.c_str(),"black","black"},		 					// lib3270_color_black
			{theme.c_str(),"deep-blue","navy"},							// lib3270_color_deep_blue
			{theme.c_str(),"orange","orange"},		 					// lib3270_color_orange
			{theme.c_str(),"purple","purple"},		 					// lib3270_color_purple
			{theme.c_str(),"dark-green","darkgreen"},					// lib3270_color_dark_green
			{theme.c_str(),"dark-turquoise","darkturquoise"},			// lib3270_color_dark_turquoise
			{theme.c_str(),"grey","grey"},			 					// lib3270_color_grey
			{theme.c_str(),"white","white"},		 					// lib3270_color_white

			{theme.c_str(),"intensity-neutral-black","dimgrey"},		// lib3270_color_intensity_neutral_black
			{theme.c_str(),"intensity-blue","lightblue"},	   			// lib3270_color_intensity_blue
			{theme.c_str(),"intensity-red","orangered"},	   			// lib3270_color_intensity_red
			{theme.c_str(),"intensity-pink","lightpink"},	   			// lib3270_color_intensity_pink
			{theme.c_str(),"intensity-green","lightgreen"},	   			// lib3270_color_intensity_green
			{theme.c_str(),"intensity-turquoise","mediumturquoise"}, 	// lib3270_color_intensity_turquoise
			{theme.c_str(),"intensity-yellow","lightyellow"},	   		// lib3270_color_intensity_yellow
			{theme.c_str(),"intensity-neutral-white","whitesmoke"},		// lib3270_color_intensity_neutral_white
			{theme.c_str(),"intensity-black","dimgrey"},		 		// lib3270_color_intensity_black
			{theme.c_str(),"intensity-deep-blue","mediumblue"},	   		// lib3270_color_intensity_deep_blue
			{theme.c_str(),"intensity-orange","darkorange"},	   		// lib3270_color_intensity_orange
			{theme.c_str(),"intensity-purple","mediumpurple"},	   		// lib3270_color_intensity_purple
			{theme.c_str(),"intensity-pale-green","palegreen"},	   		// lib3270_color_intensity_pale_green
			{theme.c_str(),"intensity-pale-turquoise","paleturquoise"},	// lib3270_color_intensity_pale_turquoise
			{theme.c_str(),"intensity-grey","lightgrey"},	   			// lib3270_color_intensity_grey
			{theme.c_str(),"intensity-white","white"},		   			// lib3270_color_intensity_white

			// Fields
			{theme.c_str(),"field-default","green"}, 					// lib3270_color_field_default
			{theme.c_str(),"field-intensified","red"},	 				// lib3270_color_field_intensified
			{theme.c_str(),"field-protected","cyan"},	 				// lib3270_color_field_protected
			{theme.c_str(),"field-protected-intensified","white"}, 		// lib3270_color_field_protected_intensified

			// OIA
			{theme.c_str(),"program-message","green"}, 					// lib3270_color_program_message

			// Selection
			{theme.c_str(),"selected-background","dimgrey"},			// lib3270_color_selected_background
		};

		return color_names[index].c_str();

	}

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
		response["foreground"] = color_name(lib3270_color_foreground(contents->attr));
		response["background"] = color_name(lib3270_color_background(contents->attr));
		return 0;
	}

	void Session::update_screen(H3270 *h3270, const lib3270_screen_contents *contents) {

//		debug("Screen updated at ", contents->row, ",", contents->col);

		exec(h3270, [contents](Udjat::Response &response) {
			response["event"] = "screen_update";
			response["row"] = contents->row;
			response["col"] = contents->col;
			load_screen_contents(NULL,contents,&response);
		});
	}

	void Session::cursor_move(H3270 *h3270, unsigned int baddr, unsigned char, unsigned short row, unsigned short col) {

		debug("Cursor moved");

		// Move cursor to new location...
		exec(h3270, [h3270, row, col, baddr](Udjat::Response &response) {

			response["event"] = "cursor_move";
			response["row"] = row;
			response["col"] = col;

		});

		// ... redraw char at the old position ...
		exec(h3270, [h3270,baddr](Session &session, Udjat::Response &response) {

			response["event"] = "screen_update";
			response["row"] = lib3270_screen_addr_to_row(h3270,session.cursor_addr);
			response["col"] = lib3270_screen_addr_to_column(h3270,session.cursor_addr);

			lib3270_screen_enumerate_char(
					h3270,
					session.cursor_addr,
					session.cursor_addr,
					(int(*)(H3270 *, const lib3270_screen_contents *, void *)) load_screen_contents,
					&response
			);

			// ... and save the new position
			session.cursor_addr = baddr;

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

	void Session::script_state(H3270 *h3270, unsigned char on, const char *symbol, const char *script_name) {

		debug("Script state changes to '", symbol, "'");
		exec(h3270, [on,symbol,script_name](Udjat::Response &response) {
			response["event"] = "script_state";
			response["state"] = (int) on;
			response["symbol"] = symbol; 
			response["name"] = script_name; 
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