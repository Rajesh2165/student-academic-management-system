#include "json_utils.hpp"
#include <cctype>
#include <cstdio>
#include <sstream>

namespace sams {

std::string json_escape(const std::string& s) {
    std::string o; o.reserve(s.size()+8);
    for (unsigned char c : s) {
        switch(c){
            case '"': o+="\\\""; break; case '\\': o+="\\\\"; break;
            case '\b': o+="\\b"; break; case '\f': o+="\\f"; break;
            case '\n': o+="\\n"; break; case '\r': o+="\\r"; break;
            case '\t': o+="\\t"; break;
            default: if(c<0x20){char b[8];snprintf(b,8,"\\u%04x",c);o+=b;}else o+=(char)c;
        }
    }
    return o;
}

std::string json_num(double v) {
    std::ostringstream oss; oss.precision(2); oss << std::fixed << v;
    std::string s = oss.str();
    if (s.find('.')!=std::string::npos) {
        while(!s.empty()&&s.back()=='0') s.pop_back();
        if(!s.empty()&&s.back()=='.') s.pop_back();
    }
    return s;
}

namespace {
void skipWs(const std::string& s, size_t& i){
    while(i<s.size()&&std::isspace((unsigned char)s[i]))++i;
}
bool parseStr(const std::string& s, size_t& i, std::string& out){
    if(i>=s.size()||s[i]!='"') return false; ++i; out.clear();
    while(i<s.size()){
        char c=s[i++];
        if(c=='"') return true;
        if(c=='\\'){
            if(i>=s.size()) return false;
            char e=s[i++];
            switch(e){
                case '"': out+='"'; break; case '\\': out+='\\'; break;
                case '/': out+='/'; break; case 'b': out+='\b'; break;
                case 'f': out+='\f'; break; case 'n': out+='\n'; break;
                case 'r': out+='\r'; break; case 't': out+='\t'; break;
                case 'u':{
                    if(i+4>s.size()) return false;
                    unsigned u=0;
                    for(int k=0;k<4;++k){
                        char h=s[i++]; u<<=4;
                        if(h>='0'&&h<='9') u|=(h-'0');
                        else if(h>='a'&&h<='f') u|=(h-'a'+10);
                        else if(h>='A'&&h<='F') u|=(h-'A'+10);
                        else return false;
                    }
                    if(u<0x80) out+=(char)u;
                    else if(u<0x800){out+=(char)(0xC0|(u>>6));out+=(char)(0x80|(u&0x3F));}
                    else{out+=(char)(0xE0|(u>>12));out+=(char)(0x80|((u>>6)&0x3F));out+=(char)(0x80|(u&0x3F));}
                    break;
                }
                default: return false;
            }
        } else out+=c;
    }
    return false;
}
} // anon

bool parse_flat_json(const std::string& body, std::map<std::string,std::string>& out){
    out.clear(); size_t i=0; skipWs(body,i);
    if(i>=body.size()||body[i]!='{') return false; ++i; skipWs(body,i);
    if(i<body.size()&&body[i]=='}') return true;
    while(i<body.size()){
        skipWs(body,i);
        std::string key; if(!parseStr(body,i,key)) return false;
        skipWs(body,i); if(i>=body.size()||body[i]!=':') return false; ++i; skipWs(body,i);
        if(i>=body.size()) return false;
        std::string val;
        if(body[i]=='"'){ if(!parseStr(body,i,val)) return false; }
        else {
            size_t st=i;
            while(i<body.size()&&body[i]!=','&&body[i]!='}'&&!std::isspace((unsigned char)body[i]))++i;
            if(i==st) return false;
            val=body.substr(st,i-st); if(val=="null") val.clear();
        }
        out[key]=val; skipWs(body,i);
        if(i<body.size()&&body[i]==','){++i; continue;}
        if(i<body.size()&&body[i]=='}'){ ++i; skipWs(body,i); return i==body.size(); }
        return false;
    }
    return false;
}

std::string student_to_json(const Student& s){
    std::ostringstream o;
    o<<"{"
     <<"\"id\":\""<<json_escape(s.id)<<"\","
     <<"\"name\":\""<<json_escape(s.name)<<"\","
     <<"\"department\":\""<<json_escape(s.department)<<"\","
     <<"\"year\":"<<s.year<<","
     <<"\"contact\":\""<<json_escape(s.contact)<<"\","
     <<"\"createdAt\":\""<<json_escape(s.created_at)<<"\""
     <<"}";
    return o.str();
}

std::string marks_to_json(const MarksRecord& m){
    std::ostringstream o;
    o<<"{"
     <<"\"studentId\":\""<<json_escape(m.student_id)<<"\","
     <<"\"subjects\":["<<json_num(m.subjects[0])<<","<<json_num(m.subjects[1])<<","
       <<json_num(m.subjects[2])<<","<<json_num(m.subjects[3])<<","<<json_num(m.subjects[4])<<"],"
     <<"\"subject1\":"<<json_num(m.subjects[0])<<","
     <<"\"subject2\":"<<json_num(m.subjects[1])<<","
     <<"\"subject3\":"<<json_num(m.subjects[2])<<","
     <<"\"subject4\":"<<json_num(m.subjects[3])<<","
     <<"\"subject5\":"<<json_num(m.subjects[4])<<","
     <<"\"total\":"<<json_num(m.total)<<","
     <<"\"maxTotal\":"<<json_num(TOTAL_MAX_MARKS)<<","
     <<"\"average\":"<<json_num(m.average)<<","
     <<"\"percentage\":"<<json_num(m.percentage)<<","
     <<"\"grade\":\""<<json_escape(m.grade)<<"\","
     <<"\"status\":\""<<json_escape(m.status)<<"\","
     <<"\"passingMarksPerSubject\":"<<json_num(PASSING_MARKS_PER_SUBJECT)<<","
     <<"\"updatedAt\":\""<<json_escape(m.updated_at)<<"\""
     <<"}";
    return o.str();
}

std::string report_to_json(const StudentReport& r){
    return "{\"student\":"+student_to_json(r.student)+","
           "\"hasMarks\":"+(r.has_marks?"true":"false")+","
           "\"marks\":"+(r.has_marks?marks_to_json(r.marks):"null")+"}";
}

std::string dashboard_to_json(const DashboardSummary& d){
    std::ostringstream o;
    o<<"{"
     <<"\"totalStudents\":"<<d.total_students<<","
     <<"\"totalSubjects\":"<<d.total_subjects<<","
     <<"\"passedStudents\":"<<d.passed_students<<","
     <<"\"failedStudents\":"<<d.failed_students<<","
     <<"\"pendingStudents\":"<<d.pending_students<<","
     <<"\"classAveragePercentage\":"<<json_num(d.class_average_pct)<<","
     <<"\"passingMarksRule\":"<<json_num(d.passing_marks_rule)<<","
     <<"\"recentStudents\":[";
    for(size_t i=0;i<d.recent_students.size();++i){
        if(i) o<<","; o<<report_to_json(d.recent_students[i]);
    }
    o<<"]}";
    return o.str();
}

std::string error_json(const std::string& m){ return "{\"error\":\""+json_escape(m)+"\"}"; }
std::string message_json(const std::string& m){ return "{\"message\":\""+json_escape(m)+"\"}"; }

} // namespace sams
