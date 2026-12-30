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
 #include <udjat/tools/file/path.h>
 #include <udjat/tools/string.h>
 #include <udjat/tools/http/status.h>
 #include <udjat/tools/http/exception.h>
 #include <udjat/tools/response.h>
 #include <udjat/tools/memory.h>
 #include <sstream>
 #include <session.h>

 using namespace std;
 using namespace Udjat;

 static const struct {
	const char *name;
	unsigned int flag;
	bool def;
	const char *message;
 } features[] = {

	// https://github.com/civetweb/civetweb/blob/master/docs/api/mg_init_library.md

	{ "files",			MG_FEATURES_FILES,				true,	"This server is able to serve files."			},
	{ "tls", 			MG_FEATURES_TLS,				false,	"Support for HTTPS is active."					},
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
 static int http_error(struct mg_connection *conn, int code, const char *message) noexcept;

 namespace pw3270d {
	
	Application::Application(int argc, char **argv) : Udjat::SystemService(argc,argv) {

		// Setup civetweb
		g_main_context_get_thread_default();

		// Init library
		unsigned int enabled_features;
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
			enabled_features = mg_init_library(init);	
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
			callbacks.http_error = http_error;

			if(enabled_features & MG_FEATURES_TLS) {
				callbacks.init_ssl = (int (*)(void *, void *)) init_ssl;
			}

			Config::Value<string> listening_ports{
				"civetweb",
				"listening-ports",
				"localhost:8370"
			};

			Config::Value<string> request_timeout_ms{
				"civetweb",
				"request-timeout-ms",
				"10000"
			};
			
			Config::Value<string> enable_auth_domain_check{
				"civetweb",
				"enable-auth-domain-check",
				"no"
			};

			Config::Value<string> document_root{
				"civetweb",
				"document-root",
#ifdef DEBUG
				"./htdocs"
#else
				""
#endif
			};

			if(document_root.empty()) {
				document_root.assign(DataDir{"htdocs"}.c_str());
			}
				
			// Resolve real path for document_root
			{
				auto path = File::Path{document_root.c_str()}.realpath();
				path.mkdir();
				document_root.assign(path.c_str());
			}

			/// @brief default index files (e.g. index.html,index.htm)
			Config::Value<string> index_files{
				"civetweb",
				"index-files",
				"index.html"
			};

			Config::Value<string> enable_directory_listing{
				"civetweb",
				"enable-directory-listing",
				"no"
			};

			Config::Value<string> static_file_max_age{
				"civetweb",
				"static-file-max-age",
				"60"
			};

			/// @brief caching headers for static files
			Config::Value<string> static_file_cache_control{
				"civetweb",
				"static-file-cache-control",
#ifdef DEBUG
				"no-cache, no-store, must-revalidate"
#else
				// Long cache + revalidation
				"public, max-age=31536000, immutable"
#endif
			};

			/// @brief files to never serve	
			Config::Value<string> hide_files_patterns {
				"civetweb",
				"hide-files-patterns",
				".*|*.bak|*~"
			};

			Config::Value<string> ssl_cert_file{
				"civetweb",
				"ssl-cert-file",
#ifdef DEBUG
				"./certs/server.pem"
#else
				""
#endif
			};

			if(ssl_cert_file.empty()) {
				ssl_cert_file.assign(String{DataDir{"certs"}.c_str(),"server.pem"}.c_str());
			}

			Logger::String{"Using certificate '",ssl_cert_file.c_str(),"'"}.info(PACKAGE_NAME);

			const char *options[] = {
				"listening_ports",listening_ports.c_str(),
				"request_timeout_ms",request_timeout_ms.c_str(),
				"enable_auth_domain_check",enable_auth_domain_check.c_str(),
				"document_root", document_root.c_str(),
				"index_files", index_files.c_str(),
				"enable_directory_listing", enable_directory_listing.c_str(),
				"static_file_max_age", static_file_max_age.c_str(),
				"static_file_cache_control", static_file_cache_control.c_str(),
				"hide_files_patterns", hide_files_patterns.c_str(),
				"ssl_certificate", ssl_cert_file.c_str(),
				NULL
			};
		
			{
				struct mg_error_data error_data;
				memset(&error_data,0,sizeof(error_data));

				struct mg_init_data init_data;
				memset(&init_data,0,sizeof(init_data));

				init_data.callbacks = &callbacks;
				init_data.user_data = this;
				init_data.configuration_options = options;

				char err_buf[256] = {0};
				error_data.text = err_buf;
				error_data.text_buffer_size = sizeof(err_buf);

				civetweb.ctx = mg_start2(&init_data, &error_data);

				if (civetweb.ctx == NULL) {
					throw runtime_error(err_buf);
				}
			}

			Logger::String{"Listening on ",mg_get_option(civetweb.ctx,"listening_ports")}.info("civetweb");
			if(enabled_features & MG_FEATURES_FILES) {
				Logger::String{"Document root: ",mg_get_option(civetweb.ctx,"document_root")}.info("civetweb");			
			}

			mg_set_request_handler(
				civetweb.ctx, 
				"/" PRODUCT_NAME "/static", 
				(mg_request_handler) static_handler, 
				this
			);

			mg_set_request_handler(
				civetweb.ctx,
				"/" PRODUCT_NAME "/session",
				(mg_request_handler) session_handler,
				this
			);

			mg_set_websocket_handler(
				civetweb.ctx, 
				"/" PRODUCT_NAME "/ws", 
				(mg_websocket_connect_handler) ws_connect, 
				(mg_websocket_ready_handler) ws_ready,             
				(mg_websocket_data_handler) ws_data, 
				(mg_websocket_close_handler) ws_close, 
				this
			);

		}

		Logger::String{
			"Sessions will connect to '",
			Config::Value<String>{"tn3270-session","url","${LIB3270_DEFAULT_HOST}"}.expand().c_str(),
			"'"
		}.info();

		Session::initialize();
		
	}

	Application::~Application() {
	
		if(civetweb.ctx) {
			mg_stop(civetweb.ctx);
		}

		mg_exit_library();

		if(ssl.cert) {
			X509_free(ssl.cert);
		}

		if(ssl.pkey) {
			EVP_PKEY_free(ssl.pkey);
		}

	}

	int Application::start() {
		Logger::redirect();
		return super::start();
	}

	int Application::stop() {

		return super::stop();

	}

 	int Application::exec(struct mg_connection *conn, const std::function<HTTP::StatusCode (struct mg_connection *conn, const struct mg_request_info *info)> &callback) noexcept {

		const struct mg_request_info *info = mg_get_request_info(conn);
		
		try {

			if(!info || !info->request_method) {
				throw HTTP::Exception{HTTP::BadRequest};
			}

			debug("Processing ",info->request_method," ",info->local_uri);

			return (int) callback(conn,info);

		} catch(const std::exception &e) {

			debug("--> Exception ");

			HTTP::Status status{e,MimeType::json};
			status.timestamp.expiration = 0;

			Logger::String{
				info->remote_addr," ",status.c_str()
			}.error();

			// Serialize error.
			stringstream response;
			status.serialize(response);

			string text = response.str();

			// Send response, setup headers from status.
			
			int code = (int) status;
			mg_response_header_start(conn, (int) status);
			mg_response_header_add(conn, "Content-Length", std::to_string(text.size()).c_str(), -1);

			// Setup response headers.
			status.http_headers([conn](const char *name, const char *value){
				debug("header: ",name,"='",value,"'");
				mg_response_header_add(conn, name, value, -1);
			});

			mg_response_header_send(conn);
            mg_write(conn,text.c_str(),text.size());

			return code;
		}

	}

	int Application::exec(struct mg_connection *conn, const std::function<void(std::shared_ptr<Session> session, Response &response)> &callback) noexcept {

		stringstream stream;

		try {

			Response response;
			callback(Session::find(conn),response);
			response.serialize(stream);

		} catch(const std::exception &e) {

			debug("--> Exception ");

			HTTP::Status status{e,MimeType::json};
			status.timestamp.expiration = 0;

			Logger::String{
				mg_get_request_info(conn)->remote_addr," ",status.c_str()
			}.error();

			// Serialize error.
			status.serialize(stream);

		}

		string text = stream.str();
		mg_websocket_write(conn, MG_WEBSOCKET_OPCODE_TEXT, text.c_str(), text.size());
		
		return 1;

	}

	HTTP::StatusCode Application::send(HTTP::StatusCode code, struct mg_connection *conn, const Udjat::Response &response) {

		if(Logger::enabled(Logger::Debug)) {
				const struct mg_request_info *request_info = mg_get_request_info(conn);
				Logger::String{
						request_info->remote_addr," ",
						request_info->local_uri," Sending response ",
						code
				}.info();
		}

		string payload;
		{
			stringstream out;
			response.serialize(out);
			payload = out.str();
		}

		size_t length = payload.size();
		mg_response_header_start(conn, code);
		mg_response_header_add(conn, "Content-Length", std::to_string(length).c_str(), -1);

		mg_response_header_send(conn);
		if(length) {
			mg_write(conn, payload.c_str(), length);
		}

		return code;
	}

	int Application::init_ssl(SSL_CTX *ctx, Application *app) {

		Config::Value<string> cert_file{
			"civetweb",
			"ssl-cert-file",
#ifdef DEBUG
			"./certs/server.pem"
#else
			DataDir{"certs/server.pem"}.c_str()
#endif
		};

		if(access(cert_file.c_str(), R_OK) != 0) {
			Logger::String{"SSL certificate file '",cert_file.c_str(),"' is not readable"}.error("civetweb");
			return -1;
		}
		
		Config::Value<string> key_file{
			"civetweb",
			"ssl-key-file",
#ifdef DEBUG
				"./certs/server.key"
#else
				DataDir{"certs/server.key"}.c_str()
#endif
		};

		if(access(key_file.c_str(), R_OK) != 0) {
			Logger::String{"SSL key file '",key_file.c_str(),"' is not readable"}.error("civetweb");
			return -1;
		}

		auto cert_bio = make_handle<BIO>(BIO_new_file(cert_file.c_str(), "r"), BIO_free);
		if(!cert_bio) {
			Logger::String{"Failed to open SSL certificate file '",cert_file.c_str(),"'"}.error("civetweb");
			return -1;
		}

		auto key_bio = make_handle<BIO>(BIO_new_file(key_file.c_str(), "r"), BIO_free);
		if(!key_bio) {
			Logger::String{"Failed to open SSL key file '",key_file.c_str(),"'"}.error("civetweb");
			return -1;
		}

		app->ssl.cert = PEM_read_bio_X509(cert_bio.get(), NULL, NULL, NULL);
		if(!app->ssl.cert || SSL_CTX_use_certificate(ctx, app->ssl.cert) != 1) {
			Logger::String{"Failed to load SSL certificate from file '",cert_file.c_str(),"'"}.error("civetweb");
			return -1;
		}

		app->ssl.pkey = PEM_read_bio_PrivateKey(key_bio.get(), NULL, NULL, NULL);
		if(!app->ssl.pkey || SSL_CTX_use_PrivateKey(ctx, app->ssl.pkey) != 1) {
			Logger::String{"Failed to load SSL private key from file '",key_file.c_str(),"'"}.error("civetweb");
			return -1;
		}

		if (SSL_CTX_check_private_key(ctx) != 1) {
			Logger::String{"SSL private key does not match certificate."}.error("civetweb");
			return -1;
		}

		return 1;

	}

 }

 int log_message(const struct mg_connection *, const char *message) {
	Logger::String{message}.info("civetweb");
	return 1;
 }

 int http_error(struct mg_connection *conn, int code, const char *errmsg) noexcept {
	const struct mg_request_info *req_info = mg_get_request_info(conn);
	const char *client_ip = (req_info != NULL) ? req_info->remote_addr : "unknown";
	const char *message = (errmsg != NULL) ? errmsg : "No message provided";
	Logger::String{client_ip," ",req_info->request_uri," ",message}.error("civetweb");
	return 1;
 }

