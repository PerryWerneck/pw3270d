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

 #define LOG_DOMAIN "kybd"

 #include <config.h>
 #include <udjat/defs.h>
 #include <keyboard.h>
 #include <vector>
 #include <string>
 #include <cstring>
 #include <udjat/tools/logger.h>
 #include <udjat/tools/configuration.h>
 #include <lib3270/keyboard.h>

 using namespace Udjat;
 using namespace std;

 namespace Keyboard {

	const LIB3270_ACTION * Event::get_action() const {

		struct Mapping {
			string code;
			const LIB3270_ACTION *action;
			Mapping(const string &c, const LIB3270_ACTION *a) : code{c}, action{a} {
			}
		};

		class Container : public vector<Mapping> {
		private:

			Container() {
			}

		public:
			static Container & get_instance() {
				static Container instance;
				return instance;
			}

			const LIB3270_ACTION * action(const Event &event) noexcept {
				
				if(event.code && *event.code) {

					String code = {
						event.shift ? "Shift-" : "",
						event.ctrl ? "Ctrl-" : "",
						event.alt ? "Alt-" : "",
						event.code
					};

					debug("Searching for action '",code.c_str(),"'");

					// Scan already mapped actions.
					for(const auto &mapping : *this) {
						if(!strcasecmp(mapping.code.c_str(),code.c_str())) {
							return mapping.action;
						}
					}

					// Check for new mapping
					Config::Value<string> new_mapping{"keyboard-mappings",code.c_str(),event.code};
					for(const LIB3270_ACTION *action = lib3270_get_actions();action->name;action++) {
						if(!strcasecmp(action->name,new_mapping.c_str())) {
							// Found mapping
							emplace_back(code.c_str(),action);
							Logger::String{"Mapping key '",code.c_str(),"' to action '",action->name,"'"}.trace();
							return action;
						}
					}

					Logger::String{"Cant find action '",code.c_str(),"', ignoring"}.warning();
				};

				return NULL;
			}
		};
	
		return Container::get_instance().action(*this);

	}

	int Keyboard::Event::activate(H3270 *hSession) {

		static const char *ignored[] = {
			"shift",
			"capslock"
		};

		if(key && *key) {
			for(const char *key : ignored) {
				if(!strcasecmp(this->key,key)) {
					return 0;
				}
			}
		}

		// First check for action
		if(code && *code) {
			const LIB3270_ACTION *action = get_action();
			if(action) {
				if(action->activatable(hSession)) {
					debug("Activating action '",action->name,"'");
					int rc = action->activate(hSession,"");
					debug("Action '",action->name,"' returned '",strerror(rc),"' (rc=",rc,")");
					return rc;
				}
				return EPERM;
			}
		}

		if(alt || ctrl || meta) {
			return ENOENT;
		}

		if(key && *key) {
			const char *ptr = key;
			while(*ptr) {
				ptr = lib3270_keyboard_emulate_input(hSession,ptr,0);
				if(!ptr) {
					return errno;
				}
			}
			return 0;
		}

// altKey: 0
// code: ""
// ctrlKey: 0
// event: "keypress"
// key: "x"
// location: 0
// metaKey: 0
// repeat: 0
// shiftKey: 0

		return ENOENT;
	}


 }
