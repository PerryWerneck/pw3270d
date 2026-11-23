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
 #include <udjat/tools/systemservice.h>
 #include <civetweb.h>
 #include <glib.h>

 namespace pw3270d {

	class Application : public Udjat::SystemService {
	private:

		struct {
			mg_context *ctx = nullptr;
		} civetweb;


		static int static_handler(struct mg_connection *conn, Application *app);
		static int ws_connect(const struct mg_connection *conn, Application *app);
		static void ws_ready(struct mg_connection *conn, Application *app);
		static int ws_data(struct mg_connection *conn, int bits, char *data, size_t len, Application *app);
		static void ws_close(const struct mg_connection *conn, Application *app);

	public:
		Application(int argc, char **argv);
		~Application() override;

		int start() override;
		int stop() override;

	};

 }

