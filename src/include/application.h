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
 #include <udjat/tools/systemservice.h>
 #include <civetweb.h>
 #include <openssl/ssl.h>
 #include <functional>
 #include <udjat/tools/http/statuscodes.h>
 #include <glib.h>
 #include <functional>
 #include <session.h>

 namespace pw3270d {

	class Application : public Udjat::SystemService {
	private:

		struct {
			mg_context *ctx = nullptr;
		} civetweb;

		struct {
			X509 *cert = NULL;
			EVP_PKEY *pkey = NULL;
		} ssl;

		static Udjat::HTTP::StatusCode send(Udjat::HTTP::StatusCode code, struct mg_connection *conn, const Udjat::Response &response);

		static int static_handler(struct mg_connection *conn, Application *app);
		static int init_ssl(SSL_CTX *ctx, Application *app);

		// Method	Path					Role
		// POST		/pw3270/session			create, return UUID
		// GET		/pw3270/session/{uuid}	status / screen metadata
		// DELETE	/pw3270/session/{uuid}	destroy
		// WS		/pw3270/ws/{uuid}		attach the live terminal
		static int session_handler(struct mg_connection *conn, Application *app);

		static int ws_connect(struct mg_connection *conn, Application *app);
		static void ws_ready(struct mg_connection *conn, Application *app);
		static int ws_data(struct mg_connection *conn, int bits, char *data, size_t len, Application *app);
		static void ws_close(struct mg_connection *conn, Application *app);

		/// @brief Execute function, handle exceptions.
		/// @param conn The connection.
		/// @param callback The callback to handle the connection.
		/// @return HTTP return code.
		int exec(struct mg_connection *conn, const std::function<Udjat::HTTP::StatusCode(struct mg_connection *, const struct mg_request_info *)> &callback) noexcept;

		/// @brief Execute function, handle exceptions, update response.
		/// @return status for the connection.
		/// @retval 1 keeps the connection open
		/// @retval 0 closes the connection

		int exec(struct mg_connection *conn, const std::function<void(std::shared_ptr<Session> session, Udjat::Response &response)> &callback) noexcept;

	public:
		Application(int argc, char **argv);
		~Application() override;

		int start() override;
		int stop() override;

	};

 }

