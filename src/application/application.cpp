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
 #include <thread>
 #include <application.h>
 #include <udjat/tools/logger.h>
 #include <civetweb.h>
 #include <string>
 #include <udjat/tools/configuration.h>
 #include <glib.h>

 using namespace std;
 using namespace Udjat;

 static const struct {
	const char *name;
	unsigned int flag;
	bool def;
	const char *message;
 } features[] = {

	// https://github.com/civetweb/civetweb/blob/master/docs/api/mg_init_library.md

	{ "files",			MG_FEATURES_FILES,				false,	"This server is able to serve files."			},
	{ "tls", 			MG_FEATURES_TLS,				true,	"Support for HTTPS is active."					},
	{ "cgi", 			MG_FEATURES_CGI,				false,	"CGI scripts can be called by this webserver."	},
	{ "ipv6", 			MG_FEATURES_IPV6,				true,	"Support IPv6 is active."	},
	{ "lua",			MG_FEATURES_LUA,				false,	"Support for Lua scripts and Lua server pages is active."	},
	{ "ssjs",			MG_FEATURES_SSJS,				false,	"Support for server side JavaScript."	},
	{ "cache",			MG_FEATURES_CACHE,				true,	"Support for caching is enabled."	},
	{ "stats",			MG_FEATURES_STATS,				false,	"This web server will collect data for server statistics."	},
	{ "compression",	MG_FEATURES_COMPRESSION,		true,	"This web server may use ZLIB for on the fly data compression."	},
#ifdef MG_FEATURES_HTTP2
	{ "http2",			MG_FEATURES_HTTP2,				false,	"This web server will accept HTTP/2 connections over HTTPS."	},
#endif // MG_FEATURES_HTTP2
#ifdef MG_FEATURES_X_DOMAIN_SOCKET
	{ "domain",			MG_FEATURES_X_DOMAIN_SOCKET,	false,	"This web server will allow to bind to domain sockets, in addition to TCP sockets."	},
#endif // MG_FEATURES_X_DOMAIN_SOCKET
	{ "all",			MG_FEATURES_ALL,				false,	nullptr	},

 };

 static int log_message(const struct mg_connection *conn, const char *message);
// static int http_error(struct mg_connection *conn, int code, const char *message) noexcept;

 namespace pw3270d {
	
	Application::Application(int argc, char **argv) : Udjat::SystemService(argc,argv) {

		// Setup civetweb
		g_main_context_get_thread_default();

		// Init library
		{
			unsigned int init = MG_FEATURES_WEBSOCKET;	// WebSocket is required.

			Logger::String info{"CivetWeb Features: "};
			for(const auto feature : features) {

				if(Config::Value<bool>("civetweb-features",feature.name,feature.def)) {
					init |= feature.flag;
					info += " ";
					info += feature.name;
				}

			}
			auto enabled_features = mg_init_library(init);	
			for(const auto feature : features) {
				if((feature.flag != MG_FEATURES_ALL) && (enabled_features & feature.flag)) {
					if(feature.message) {
						Logger::String{feature.message}.info("civetweb");
					} else {
						Logger::String{"Feature '",feature.name,"' is active"}.info("civetweb");
					}
				}
			}
	
		}

		// Start civetweb
		{

			struct mg_callbacks callbacks;
			memset(&callbacks,0,sizeof(callbacks));
			callbacks.log_message = log_message;
//			callbacks.http_error = http_error;

			Config::Value<string> listening_ports{
				"civetweb",
				"listening_ports",
				"localhost:8370"
			};

			Config::Value<string> request_timeout_ms{
				"civetweb",
				"request_timeout_ms",
				"10000"
			};
			
			Config::Value<string> enable_auth_domain_check{
				"civetweb",
				"enable_auth_domain_check",
				"no"
			};

			const char *options[] = {
				"listening_ports",listening_ports.c_str(),
				"request_timeout_ms",request_timeout_ms.c_str(),
				"enable_auth_domain_check",enable_auth_domain_check.c_str(),
				NULL
			};

			civetweb.ctx = mg_start(&callbacks, this, options);

			if (civetweb.ctx == NULL) {
				throw runtime_error("mg_start failed.");
			}

			// mg_set_request_handler(ctx, "/", (mg_request_handler) default_handler, this);

		}

	}

	Application::~Application() {
	
		if(civetweb.ctx) {
			mg_stop(civetweb.ctx);
		}

		mg_exit_library();

	}

	int Application::start() {

		return super::start();
	}

	int Application::stop() {

		return super::stop();

	}

 }

 int log_message(const struct mg_connection *, const char *message) {
	Logger::String{message}.info("civetweb");
	return 1;
 }

//  int http_error(struct mg_connection *conn, int code, const char *message) noexcept {

// 	debug("Callback ",__FUNCTION__," called, formatting output");
	
// 	CivetWeb::Connection connection{conn};
// 	connection.error((HTTP::StatusCode) code, message);

// 	HTTP::Status status{connection.mimetype()};
// 	status.assign(
// 		(HTTP::StatusCode) code,
// 		message
// 	);

// 	connection.send(
// 		status,
// 		strncasecmp("/api/",mg_get_request_info(conn)->local_uri,5) == 0
// 	);

// 	return 0;
//  }


 
