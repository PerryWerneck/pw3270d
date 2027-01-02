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
 
 #include <config.h>
 #include <udjat/defs.h>
 #include <uuid/uuid.h>
 #include <udjat/tools/singleton.h>
 #include <lib3270/screen.h>
 #include <lib3270/oia.h>
 #include <lib3270.h>
 #include <civetweb.h>
 #include <ctime>
 #include <udjat/tools/string.h>
 #include <mutex>
 #include <memory>
 #include <glib.h>

 namespace pw3270d {

	class UDJAT_PRIVATE Session {
	private:

		class Controller;
		
		std::recursive_mutex guard;

		struct mg_connection *conn = nullptr;

		H3270 *tn3270 = nullptr;
		uuid_t uuid;
		time_t activity = time(0);
		int cursor_addr = 0;

		static void exec(H3270 *h3270, const std::function<void(Session &session, Udjat::Response &response)> &callback) noexcept;
		static void exec(H3270 *h3270, const std::function<void(Udjat::Response &response)> &callback) noexcept;
		static gboolean cleanup(Session *session);

		// lib3270 callbacks
		static void update_viewsize(H3270 *h3270, unsigned short rows, unsigned short cols);
		static void update_screen(H3270 *h3270, const lib3270_screen_contents *out);
		static int check_policy(H3270 *h3270, const char *name, int default_value);
		static void cursor_move(H3270 *h3270, unsigned int baddr, unsigned char type, unsigned short row, unsigned short col);
		static void erase(H3270 *session);
		static void update_program_message(H3270 *session, LIB3270_MESSAGE id, const char *message);
		static void update_active_state(H3270 *session, unsigned char on, const char *symbol);
		static void control_unit_state(H3270 *session, unsigned char on, const char *symbol);
		static void session_ownership_state(H3270 *session, const LIB3270_CSTATE cstate, const char *symbol);
		static void luname(H3270 *session, const char *name);
		static void script_state(H3270 *session, unsigned char on, const char *symbol, const char *script_name);

		void send(const std::string &text) noexcept;

		Session(struct mg_connection *conn);

	public:

		static void initialize();
		
		~Session();

		void exec(const std::function<void(Udjat::Response &response)> &callback) noexcept;
		void exec(const std::function<void(Session &session, Udjat::Response &response)> &callback) noexcept;
		
		/// @brief Get Session id
		Udjat::String id() const;
 
		int start() noexcept;
		int stop() noexcept;

		bool operator==(const char *id) const;

		/// @brief Find session by connection, build a new one if necessary.
		/// @param conn The connection.
		/// @return Pointer to session.
		static std::shared_ptr<Session> find(struct mg_connection *conn = nullptr);

		void process(const Udjat::Request &request) noexcept;
		void action(const char *name, const char *arg = "");
		void ready() noexcept;

		inline H3270 * lib3270_session() const noexcept {
			return tn3270;
		}

	};

 }