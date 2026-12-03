#include "academic.hpp"
#include "http_server.hpp"
#include "json_utils.hpp"
#include "storage.hpp"
#include <filesystem>
#include <iostream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace {

bool parse_int(const std::map<std::string,std::string>& m, const std::string& k, int& out){
    auto it=m.find(k); if(it==m.end()||sams::trim(it->second).empty()) return false;
    try{ size_t p=0; out=std::stoi(sams::trim(it->second),&p);
         return p==sams::trim(it->second).size(); }
    catch(...){ return false; }
}

bool parse_dbl(const std::map<std::string,std::string>& m, const std::string& k, double& out){
    auto it=m.find(k); if(it==m.end()||sams::trim(it->second).empty()) return false;
    try{ size_t p=0; out=std::stod(sams::trim(it->second),&p);
         return p==sams::trim(it->second).size(); }
    catch(...){ return false; }
}

std::string gstr(const std::map<std::string,std::string>& m, const std::string& k){
    auto it=m.find(k); return it==m.end()?"":it->second;
}

} // anon

int main(){
    fs::path root=fs::current_path();
    // Try to auto-detect project root
    if(!fs::exists(root/"frontend")) {
        fs::path parent=root.parent_path();
        if(fs::exists(parent/"frontend")) root=parent;
    }

    sams::StorageManager storage((root/"data").string());
    if(!storage.initialize()){
        std::cerr<<"[ERROR] Failed to initialize data storage at: "<<(root/"data").string()<<"\n";
        return 1;
    }

    sams::HttpServer server(8080, (root/"frontend").string());

    server.set_api_handler([&storage](const sams::HttpRequest& req) -> sams::HttpResponse {
        sams::HttpResponse res;

        // --- Health ---
        if(req.method=="GET" && req.path=="/api/health")
        { res.body="{\"status\":\"ok\",\"backend\":\"C++\"}"; return res; }

        // --- Dashboard ---
        if(req.method=="GET" && req.path=="/api/dashboard")
        { res.body=sams::dashboard_to_json(storage.get_dashboard_summary()); return res; }

        // --- Students list / add ---
        if(req.path=="/api/students"){
            if(req.method=="GET"){
                std::string q;
                auto it=req.query_params.find("q");
                if(it!=req.query_params.end()) q=sams::to_lower(sams::trim(it->second));
                auto all=storage.get_all_students();
                std::ostringstream o; o<<"["; bool first=true;
                for(auto& s:all){
                    if(!q.empty()){
                        bool m=sams::to_lower(s.id).find(q)!=std::string::npos||
                               sams::to_lower(s.name).find(q)!=std::string::npos||
                               sams::to_lower(s.department).find(q)!=std::string::npos;
                        if(!m) continue;
                    }
                    if(!first) o<<","; o<<sams::student_to_json(s); first=false;
                }
                o<<"]"; res.body=o.str(); return res;
            }
            if(req.method=="POST"){
                std::map<std::string,std::string> b;
                if(!sams::parse_flat_json(req.body,b)){res.status_code=400;res.body=sams::error_json("Invalid JSON.");return res;}
                sams::Student s;
                s.id=gstr(b,"id"); s.name=gstr(b,"name");
                s.department=gstr(b,"department"); s.contact=gstr(b,"contact");
                int yr=0;
                if(!parse_int(b,"year",yr)){res.status_code=400;res.body=sams::error_json("Year must be 1-4.");return res;}
                s.year=yr;
                sams::Student out;
                auto r=storage.add_student(s,out);
                res.status_code=r.status_code;
                res.body=r.ok?sams::student_to_json(out):sams::error_json(r.message);
                return res;
            }
        }

        // --- Single student by ID ---
        const std::string sp="/api/students/";
        if(req.path.rfind(sp,0)==0 && req.path.size()>sp.size()){
            std::string id=sams::url_decode(req.path.substr(sp.size()));
            if(req.method=="GET"){
                auto s=storage.get_student(id);
                if(!s){res.status_code=404;res.body=sams::error_json("Student not found.");return res;}
                res.body=sams::student_to_json(*s); return res;
            }
            if(req.method=="PUT"){
                std::map<std::string,std::string> b;
                if(!sams::parse_flat_json(req.body,b)){res.status_code=400;res.body=sams::error_json("Invalid JSON.");return res;}
                sams::Student u; u.id=gstr(b,"id"); u.name=gstr(b,"name");
                u.department=gstr(b,"department"); u.contact=gstr(b,"contact");
                int yr=0;
                if(!parse_int(b,"year",yr)){res.status_code=400;res.body=sams::error_json("Year must be 1-4.");return res;}
                u.year=yr;
                sams::Student out; auto r=storage.update_student(id,u,out);
                res.status_code=r.status_code;
                res.body=r.ok?sams::student_to_json(out):sams::error_json(r.message);
                return res;
            }
            if(req.method=="DELETE"){
                auto r=storage.delete_student(id);
                res.status_code=r.status_code;
                res.body=r.ok?sams::message_json(r.message):sams::error_json(r.message);
                return res;
            }
        }

        // --- Marks list ---
        if(req.method=="GET" && req.path=="/api/marks"){
            auto all=storage.get_all_marks();
            std::ostringstream o; o<<"[";
            for(size_t i=0;i<all.size();++i){if(i)o<<",";o<<sams::marks_to_json(all[i]);}
            o<<"]"; res.body=o.str(); return res;
        }

        // --- Save marks ---
        if(req.method=="POST" && req.path=="/api/marks"){
            std::map<std::string,std::string> b;
            if(!sams::parse_flat_json(req.body,b)){res.status_code=400;res.body=sams::error_json("Invalid JSON.");return res;}
            std::string sid=gstr(b,"studentId"), sname=gstr(b,"studentName");
            double subs[sams::TOTAL_SUBJECTS]={};
            for(int i=0;i<sams::TOTAL_SUBJECTS;++i){
                std::string k="subject"+std::to_string(i+1);
                if(!parse_dbl(b,k,subs[i])){
                    res.status_code=400;
                    res.body=sams::error_json("Subject "+std::to_string(i+1)+" must be 0-100.");
                    return res;
                }
            }
            sams::MarksRecord out; auto r=storage.save_marks(sid,sname,subs,out);
            res.status_code=r.status_code;
            res.body=r.ok?sams::marks_to_json(out):sams::error_json(r.message);
            return res;
        }

        // --- Delete marks ---
        const std::string mp="/api/marks/";
        if(req.method=="DELETE" && req.path.rfind(mp,0)==0 && req.path.size()>mp.size()){
            std::string id=sams::url_decode(req.path.substr(mp.size()));
            auto r=storage.delete_marks(id);
            res.status_code=r.status_code;
            res.body=r.ok?sams::message_json(r.message):sams::error_json(r.message);
            return res;
        }

        // --- Student report ---
        const std::string srp="/api/reports/student/";
        if(req.method=="GET" && req.path.rfind(srp,0)==0 && req.path.size()>srp.size()){
            std::string id=sams::url_decode(req.path.substr(srp.size()));
            auto rep=storage.get_student_report(id);
            if(!rep){res.status_code=404;res.body=sams::error_json("Report not found.");return res;}
            res.body=sams::report_to_json(*rep); return res;
        }

        // --- Class reports ---
        if(req.method=="GET" && req.path=="/api/reports/class"){
            std::string q;
            auto it=req.query_params.find("q"); if(it!=req.query_params.end()) q=it->second;
            auto reps=storage.get_class_reports(q);
            std::ostringstream o; o<<"[";
            for(size_t i=0;i<reps.size();++i){if(i)o<<",";o<<sams::report_to_json(reps[i]);}
            o<<"]"; res.body=o.str(); return res;
        }

        res.status_code=404; res.body=sams::error_json("Endpoint not found.");
        return res;
    });

    if(!server.start()) return 1;
    return 0;
}
