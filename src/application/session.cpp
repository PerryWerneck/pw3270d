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
 #include <udjat/tools/configuration.h>
 #include <udjat/tools/intl.h>
 #include <session.h>
 #include <string>

 using namespace Udjat;
 using namespace std;

 namespace pw3270d {

	Session::Session() : tn3270{lib3270_session_new(Config::Value<string>{"tn3270-session","model","5"}.c_str(),1)} {
		uuid_generate(uuid);
		sessions.getInstance().push_back(this);
	}

	Session::~Session() {
		uuid_clear(uuid);
		lib3270_session_free(tn3270);
		sessions.getInstance().remove(this);
	}

	Udjat::String Session::id() const {
		char str[UUID_STR_LEN];
		uuid_unparse(uuid, str);
		return str;
	}

	Session * Session::Container::find(const char *id) const noexcept {

		uuid_t uuid;
		
		if(uuid_parse(id,uuid)) {
			throw invalid_argument(id);
		}

		std::lock_guard<std::mutex> lock(guard);
		for(const auto session : *this) {
			if(!uuid_compare(session->uuid,uuid)) {
				return session;
			}
		}

		throw runtime_error(_("Cant find requested session"));
	}

	bool Session::operator==(const char *id) const {

		uuid_t uuid;
		
		if(uuid_parse(id,uuid)) {
			throw invalid_argument(id);
		}

		return uuid_compare(uuid,this->uuid) == 0;

	}

 }