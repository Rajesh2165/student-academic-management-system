#include "http_server.hpp"
#include "academic.hpp"
#include "json_utils.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  pragma comment(lib,"ws2_32.lib")
   using SockT = SOCKET;
   constexpr SockT BAD_SOCK = INVALID_SOCKET;
#else
#  include <arpa/inet.h>
#  include <netinet/in.h>
#  include <sys/socket.h>
#  include <unistd.h>
   using SockT = int;
   constexpr SockT BAD_SOCK = -1;
#endif

namespace fs = std::filesystem;
namespace sams {

namespace {

void close_sock(SockT s){
#ifdef _WIN32 
    closesocket(s);
#else
    close(s);
#endif
}

std::string status_text(int c){
    switch(c){
        case 200: return "OK"; case 201: return "Created"; case 204: return "No Content";
        case 400: return "Bad Request"; case 403: return "Forbidden";
        case 404: return "Not Found"; case 405: return "Method Not Allowed";
        case 409: return "Conflict"; case 500: return "Internal Server Error";
        default:  return "OK";
    }
}

std::string mime(const fs::path& p){
    auto e = to_lower(p.extension().string());
    if(e==".html"||e==".htm") return "text/html; charset=utf-8";
    if(e==".css")  return "text/css; charset=utf-8";
    if(e==".js")   return "application/javascript; charset=utf-8";
    if(e==".json") return "application/json; charset=utf-8";
    if(e==".svg")  return "image/svg+xml";
    if(e==".png")  return "image/png";
    if(e==".ico")  return "image/x-icon";
    return "application/octet-stream";
}

void parse_qs(const std::string& qs, std::map<std::string,std::string>& out){
    std::istringstream ss(qs); std::string pair;
    while(std::getline(ss,pair,'&')){
        if(pair.empty()) continue;
        size_t eq=pair.find('=');
        if(eq==std::string::npos) out[url_decode(pair)]="";
        else out[url_decode(pair.substr(0,eq))]=url_decode(pair.substr(eq+1));
    }
}

bool send_all(SockT s, const char* d, size_t len){
    size_t sent=0;
    while(sent<len){
        int n=send(s,d+sent,(int)(len-sent),0);
        if(n<=0) return false; sent+=n;
    }
    return true;
}

} // anon

std::string url_decode(const std::string& s){
    std::string o; o.reserve(s.size());
    for(size_t i=0;i<s.size();++i){
        if(s[i]=='%'&&i+2<s.size()&&
           std::isxdigit((unsigned char)s[i+1])&&std::isxdigit((unsigned char)s[i+2])){
            unsigned v=0; std::istringstream ss(s.substr(i+1,2)); ss>>std::hex>>v;
            o+=(char)v; i+=2;
        } else if(s[i]=='+') o+=' ';
        else o+=s[i];
    }
    return o;
}

HttpServer::HttpServer(int port, const std::string& sd) : port_(port), static_dir_(sd) {}

void HttpServer::set_api_handler(RouteHandler h){ api_handler_=std::move(h); }

bool HttpServer::start(){
#ifdef _WIN32
    WSADATA w{}; if(WSAStartup(MAKEWORD(2,2),&w)!=0){std::cerr<<"WSA init failed\n";return false;}
#endif
    SockT srv=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(srv==BAD_SOCK){std::cerr<<"socket() failed\n";return false;}
    int opt=1;
#ifdef _WIN32
    setsockopt(srv,SOL_SOCKET,SO_REUSEADDR,(const char*)&opt,sizeof(opt));
#else
    setsockopt(srv,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt));
#endif
    sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_addr.s_addr=INADDR_ANY;
    addr.sin_port=htons((uint16_t)port_);
    if(bind(srv,(sockaddr*)&addr,sizeof(addr))<0){
        std::cerr<<"bind() on port "<<port_<<" failed — port may be in use\n";
        close_sock(srv); return false;
    }
    if(listen(srv,64)<0){std::cerr<<"listen() failed\n";close_sock(srv);return false;}
    running_=true;
    std::cout<<"====================================================\n";
    std::cout<<" Student Academic Management System  — C++ Backend\n";
    std::cout<<" Listening on http://localhost:"<<port_<<"\n";
    std::cout<<" Press Ctrl+C to stop.\n";
    std::cout<<"====================================================\n";
    while(running_){
        sockaddr_in ca{}; 
#ifdef _WIN32
        int cl=sizeof(ca);
#else
        socklen_t cl=sizeof(ca);
#endif
        SockT cli=accept(srv,(sockaddr*)&ca,&cl);
        if(cli==BAD_SOCK){if(!running_)break;continue;}
        std::thread([this,cli]{handle_client((long long)cli);}).detach();
    }
    close_sock(srv);
#ifdef _WIN32
    WSACleanup();
#endif
    return true;
}

void HttpServer::stop(){ running_=false; }

void HttpServer::handle_client(long long raw){
    SockT sock=(SockT)raw;
    std::string raw_req; char buf[4096]; size_t hend=std::string::npos;
    while(hend==std::string::npos){
        int n=recv(sock,buf,sizeof(buf),0);
        if(n<=0){close_sock(sock);return;}
        raw_req.append(buf,(size_t)n);
        hend=raw_req.find("\r\n\r\n");
        if(raw_req.size()>1024*1024){close_sock(sock);return;}
    }
    std::string hdr_part=raw_req.substr(0,hend);
    std::string body=raw_req.substr(hend+4);
    std::istringstream hs(hdr_part); std::string rl;
    if(!std::getline(hs,rl)){close_sock(sock);return;}
    if(!rl.empty()&&rl.back()=='\r') rl.pop_back();
    HttpRequest req; std::string target, ver;
    {std::istringstream rls(rl); rls>>req.method>>target>>ver;}
    std::string line; size_t clen=0;
    while(std::getline(hs,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        size_t col=line.find(':'); if(col==std::string::npos) continue;
        std::string k=to_lower(trim(line.substr(0,col))), v=trim(line.substr(col+1));
        req.headers[k]=v;
        if(k=="content-length") try{clen=(size_t)std::stoul(v);}catch(...){}
    }
    if(clen>2*1024*1024){close_sock(sock);return;}
    while(body.size()<clen){int n=recv(sock,buf,sizeof(buf),0);if(n<=0)break;body.append(buf,(size_t)n);}
    if(body.size()>clen) body.resize(clen);
    req.body=std::move(body);
    size_t qp=target.find('?');
    if(qp!=std::string::npos){req.path=target.substr(0,qp);req.query_string=target.substr(qp+1);parse_qs(req.query_string,req.query_params);}
    else req.path=target;

    HttpResponse res;
    if(req.method=="OPTIONS"){res.status_code=204;res.content_type="text/plain";res.body="";}
    else if(req.path.rfind("/api/",0)==0){
        if(api_handler_) res=api_handler_(req);
        else{res.status_code=404;res.body=error_json("No API handler.");}
    } else res=serve_static(req.path);

    std::ostringstream os;
    os<<"HTTP/1.1 "<<res.status_code<<" "<<status_text(res.status_code)<<"\r\n"
      <<"Content-Type: "<<res.content_type<<"\r\n"
      <<"Content-Length: "<<res.body.size()<<"\r\n"
      <<"Access-Control-Allow-Origin: *\r\n"
      <<"Access-Control-Allow-Methods: GET,POST,PUT,DELETE,OPTIONS\r\n"
      <<"Access-Control-Allow-Headers: Content-Type\r\n"
      <<"Cache-Control: no-store\r\n"
      <<"Connection: close\r\n\r\n";
    std::string hs2=os.str();
    send_all(sock,hs2.data(),hs2.size());
    if(!res.body.empty()) send_all(sock,res.body.data(),res.body.size());
    close_sock(sock);
}

HttpResponse HttpServer::serve_static(const std::string& rpath){
    HttpResponse res;
    std::string cp=url_decode(rpath);
    if(cp.empty()||cp=="/") cp="/index.html";
    if(cp.find("..")!=std::string::npos){res.status_code=403;res.content_type="text/plain";res.body="403 Forbidden";return res;}
    std::string rel=(!cp.empty()&&cp[0]=='/')?cp.substr(1):cp;
    std::error_code ec;
    fs::path base=fs::weakly_canonical(fs::path(static_dir_),ec);
    fs::path tgt=fs::weakly_canonical(base/rel,ec);
    if(ec||!fs::exists(tgt)||!fs::is_regular_file(tgt)){
        fs::path idx=base/"index.html";
        if(fs::path(rel).extension().empty()&&fs::exists(idx)) tgt=idx;
        else{res.status_code=404;res.content_type="text/plain";res.body="404 Not Found";return res;}
    }
    std::ifstream f(tgt,std::ios::binary); if(!f){res.status_code=500;res.content_type="text/plain";res.body="500 Read Error";return res;}
    std::ostringstream ss; ss<<f.rdbuf();
    res.status_code=200; res.content_type=mime(tgt); res.body=ss.str();
    return res;
}

} // namespace sams
