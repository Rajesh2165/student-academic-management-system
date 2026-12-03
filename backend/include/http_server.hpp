#ifndef HTTP_SERVER_HPP
#define HTTP_SERVER_HPP

#include <functional>
#include <map>
#include <string>

namespace sams {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query_string;
    std::map<std::string, std::string> query_params;
    std::map<std::string, std::string> headers;
    std::string body;
};

struct HttpResponse {
    int         status_code  = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    HttpServer(int port, const std::string& static_dir);
    void set_api_handler(RouteHandler h);
    bool start();   // blocks; returns false on bind error
    void stop();

private:
    int           port_;
    std::string   static_dir_;
    RouteHandler  api_handler_;
    bool          running_ = false;

    void          handle_client(long long client_sock);
    HttpResponse  serve_static(const std::string& path);
};

std::string url_decode(const std::string& s);

} // namespace sams
#endif // HTTP_SERVER_HPP
