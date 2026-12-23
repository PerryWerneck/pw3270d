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

 #pragma once
 #include <udjat/defs.h>
 #include <lib3270/actions.h>
 #include <udjat/tools/variant.h>

 namespace Keyboard {

	class Event {
	private:
		bool alt;
		bool ctrl;
		bool meta;
		bool shift;
		const char *key;
		const char *code;
		
		const LIB3270_ACTION *get_action() const;

	public:
		Event(const Udjat::Variant &v) : 
			alt{v["altKey"].as_bool()},
			ctrl{v["ctrlKey"].as_bool()},
			meta{v["metaKey"].as_bool()},
			shift{v["shiftKey"].as_bool()},
			key{v["key"].c_str()},
			code{v["code"].c_str()} {
		}

		int activate(H3270 *hSession);

	};



 }