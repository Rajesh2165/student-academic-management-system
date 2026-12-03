#include "storage.hpp"
#include "academic.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
namespace sams {

namespace {

std::string csv_esc(const std::string& f) {
    bool q = false;
    for (char c : f) if (c == ',' || c == '"' || c == '\n' || c == '\r') { q = true; break; }
    if (!q) return f;
    std::string o = "\"";
    for (char c : f) { if (c == '"') o += "\"\""; else o += c; }
    return o + '"';
}

std::vector<std::string> parse_csv_line(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    bool inQ = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQ) {
            if (c == '"') {
                if (i+1 < line.size() && line[i+1] == '"') { cur += '"'; ++i; }
                else inQ = false;
            } else cur += c;
        } else {
            if (c == '"') inQ = true;
            else if (c == ',') { fields.push_back(cur); cur.clear(); }
            else if (c != '\r') cur += c;
        }
    }
    fields.push_back(cur);
    return fields;
}

std::string fmt2(double v) {
    std::ostringstream o; o.precision(2); o << std::fixed << v; return o.str();
}

} // anon

StorageManager::StorageManager(const std::string& d)
    : data_dir_(d),
      students_file_((fs::path(d)/"students.csv").string()),
      marks_file_((fs::path(d)/"marks.csv").string()) {}

bool StorageManager::initialize() {
    std::lock_guard<std::mutex> lk(mutex_);
    std::error_code ec;
    fs::create_directories(data_dir_, ec);
    if (ec) return false;
    if (!fs::exists(students_file_)) persist_students();
    else load_students();
    if (!fs::exists(marks_file_)) persist_marks();
    else load_marks();
    return true;
}

bool StorageManager::load_students() {
    students_.clear();
    std::ifstream in(students_file_);
    if (!in) return false;
    std::string line; bool first = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (first) { first = false; if (line.find("id,") == 0) continue; }
        auto c = parse_csv_line(line);
        if (c.size() < 6) continue;
        Student s;
        s.id = trim(c[0]); s.name = trim(c[1]); s.department = trim(c[2]);
        try { s.year = std::stoi(trim(c[3])); } catch (...) { continue; }
        s.contact = trim(c[4]); s.created_at = trim(c[5]);
        if (!s.id.empty()) students_.push_back(std::move(s));
    }
    return true;
}

bool StorageManager::load_marks() {
    marks_.clear();
    std::ifstream in(marks_file_);
    if (!in) return false;
    std::string line; bool first = true;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        if (first) { first = false; if (line.find("student_id,") == 0) continue; }
        auto c = parse_csv_line(line);
        if (c.size() < 7) continue;
        MarksRecord r;
        r.student_id = trim(c[0]);
        bool ok = true;
        for (int i = 0; i < TOTAL_SUBJECTS; ++i) {
            try { r.subjects[i] = std::stod(trim(c[1+i])); }
            catch (...) { ok = false; break; }
        }
        if (!ok || r.student_id.empty()) continue;
        calculate_academic_result(r);
        r.updated_at = c.size() >= 12 ? trim(c[11]) : current_timestamp();
        marks_.push_back(std::move(r));
    }
    return true;
}

bool StorageManager::persist_students() {
    std::string tmp = students_file_ + ".tmp";
    { std::ofstream o(tmp, std::ios::trunc);
      if (!o) return false;
      o << "id,name,department,year,contact,created_at\n";
      for (auto& s : students_)
          o << csv_esc(s.id) <<','<< csv_esc(s.name) <<','<< csv_esc(s.department) <<','
            << s.year <<','<< csv_esc(s.contact) <<','<< csv_esc(s.created_at) <<'\n';
      o.flush(); if (!o) return false;
    }
    std::error_code ec;
    fs::rename(tmp, students_file_, ec);
    if (ec) { fs::remove(students_file_,ec); ec.clear(); fs::rename(tmp,students_file_,ec); }
    return !ec;
}

bool StorageManager::persist_marks() {
    std::string tmp = marks_file_ + ".tmp";
    { std::ofstream o(tmp, std::ios::trunc);
      if (!o) return false;
      o << "student_id,sub1,sub2,sub3,sub4,sub5,total,average,percentage,grade,status,updated_at\n";
      for (auto& r : marks_) {
          o << csv_esc(r.student_id);
          for (int i = 0; i < TOTAL_SUBJECTS; ++i) o <<','<< fmt2(r.subjects[i]);
          o <<','<< fmt2(r.total) <<','<< fmt2(r.average) <<','<< fmt2(r.percentage)
            <<','<< csv_esc(r.grade) <<','<< csv_esc(r.status) <<','<< csv_esc(r.updated_at) <<'\n';
      }
      o.flush(); if (!o) return false;
    }
    std::error_code ec;
    fs::rename(tmp, marks_file_, ec);
    if (ec) { fs::remove(marks_file_,ec); ec.clear(); fs::rename(tmp,marks_file_,ec); }
    return !ec;
}

int StorageManager::find_student_idx(const std::string& id) const {
    auto t = to_lower(trim(id));
    for (size_t i = 0; i < students_.size(); ++i)
        if (to_lower(students_[i].id) == t) return (int)i;
    return -1;
}

int StorageManager::find_marks_idx(const std::string& sid) const {
    auto t = to_lower(trim(sid));
    for (size_t i = 0; i < marks_.size(); ++i)
        if (to_lower(marks_[i].student_id) == t) return (int)i;
    return -1;
}

std::vector<Student> StorageManager::get_all_students() {
    std::lock_guard<std::mutex> lk(mutex_); return students_;
}

std::optional<Student> StorageManager::get_student(const std::string& id) {
    std::lock_guard<std::mutex> lk(mutex_);
    int i = find_student_idx(id);
    if (i < 0) return std::nullopt;
    return students_[i];
}

ServiceResult StorageManager::add_student(Student s, Student& out) {
    s.id = trim(s.id); s.name = trim(s.name);
    s.department = trim(s.department); s.contact = trim(s.contact);
    auto v = validate_student(s);
    if (!v.valid) return {false, 400, v.error};
    std::lock_guard<std::mutex> lk(mutex_);
    if (find_student_idx(s.id) >= 0)
        return {false, 409, "Student ID '" + s.id + "' already exists."};
    s.created_at = current_timestamp();
    students_.push_back(s);
    if (!persist_students()) { students_.pop_back(); return {false, 500, "Disk write failed."}; }
    out = s; return {true, 201, "Registered."};
}

ServiceResult StorageManager::update_student(const std::string& id, Student u, Student& out) {
    std::lock_guard<std::mutex> lk(mutex_);
    int idx = find_student_idx(id);
    if (idx < 0) return {false, 404, "Student '" + id + "' not found."};
    u.id = trim(u.id).empty() ? students_[idx].id : trim(u.id);
    u.name = trim(u.name); u.department = trim(u.department); u.contact = trim(u.contact);
    u.created_at = students_[idx].created_at;
    auto v = validate_student(u);
    if (!v.valid) return {false, 400, v.error};
    int dup = find_student_idx(u.id);
    if (dup >= 0 && dup != idx) return {false, 409, "ID '" + u.id + "' already taken."};
    Student prev = students_[idx];
    students_[idx] = u;
    if (!persist_students()) { students_[idx] = prev; return {false, 500, "Disk write failed."}; }
    int mi = find_marks_idx(prev.id);
    if (mi >= 0 && prev.id != u.id) { marks_[mi].student_id = u.id; persist_marks(); }
    out = u; return {true, 200, "Updated."};
}

ServiceResult StorageManager::delete_student(const std::string& id) {
    std::lock_guard<std::mutex> lk(mutex_);
    int idx = find_student_idx(id);
    if (idx < 0) return {false, 404, "Student '" + id + "' not found."};
    std::string actual = students_[idx].id;
    students_.erase(students_.begin() + idx);
    persist_students();
    int mi = find_marks_idx(actual);
    if (mi >= 0) { marks_.erase(marks_.begin() + mi); persist_marks(); }
    return {true, 200, "Deleted."};
}

ServiceResult StorageManager::save_marks(const std::string& sid, const std::string& ename,
                                          const double sub[TOTAL_SUBJECTS], MarksRecord& out) {
    auto cv = validate_marks(sub);
    if (!cv.valid) return {false, 400, cv.error};
    std::lock_guard<std::mutex> lk(mutex_);
    int si = find_student_idx(sid);
    if (si < 0) return {false, 404, "Student '" + sid + "' not found."};
    if (!ename.empty() && to_lower(trim(ename)) != to_lower(students_[si].name))
        return {false, 400, "Name does not match registered name."};
    MarksRecord r;
    r.student_id = students_[si].id;
    for (int i = 0; i < TOTAL_SUBJECTS; ++i) r.subjects[i] = sub[i];
    calculate_academic_result(r);
    r.updated_at = current_timestamp();
    int mi = find_marks_idx(r.student_id);
    if (mi >= 0) marks_[mi] = r; else marks_.push_back(r);
    if (!persist_marks()) return {false, 500, "Disk write failed."};
    out = r; return {true, 200, "Marks saved."};
}

ServiceResult StorageManager::delete_marks(const std::string& sid) {
    std::lock_guard<std::mutex> lk(mutex_);
    int mi = find_marks_idx(sid);
    if (mi < 0) return {false, 404, "No marks for '" + sid + "'."};
    marks_.erase(marks_.begin() + mi); persist_marks();
    return {true, 200, "Marks deleted."};
}

std::vector<MarksRecord> StorageManager::get_all_marks() {
    std::lock_guard<std::mutex> lk(mutex_); return marks_;
}

std::optional<StudentReport> StorageManager::get_student_report(const std::string& id) {
    std::lock_guard<std::mutex> lk(mutex_);
    int si = find_student_idx(id); if (si < 0) return std::nullopt;
    StudentReport r; r.student = students_[si];
    int mi = find_marks_idx(r.student.id);
    if (mi >= 0) { r.has_marks = true; r.marks = marks_[mi]; }
    return r;
}

std::vector<StudentReport> StorageManager::get_class_reports(const std::string& query) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto q = to_lower(trim(query));
    std::vector<StudentReport> res;
    for (auto& s : students_) {
        if (!q.empty()) {
            bool m = to_lower(s.id).find(q)!=std::string::npos ||
                     to_lower(s.name).find(q)!=std::string::npos;
            if (!m) continue;
        }
        StudentReport r; r.student = s;
        int mi = find_marks_idx(s.id);
        if (mi >= 0) { r.has_marks = true; r.marks = marks_[mi]; }
        res.push_back(std::move(r));
    }
    return res;
}

DashboardSummary StorageManager::get_dashboard_summary() {
    std::lock_guard<std::mutex> lk(mutex_);
    DashboardSummary d;
    d.total_students = (int)students_.size();
    d.total_subjects = TOTAL_SUBJECTS;
    d.passing_marks_rule = PASSING_MARKS_PER_SUBJECT;
    double pctSum = 0; int evalCnt = 0;
    for (auto& s : students_) {
        int mi = find_marks_idx(s.id);
        if (mi >= 0) {
            ++evalCnt; pctSum += marks_[mi].percentage;
            if (marks_[mi].status == "Pass") ++d.passed_students;
            else ++d.failed_students;
        } else ++d.pending_students;
    }
    if (evalCnt > 0) d.class_average_pct = std::round((pctSum/evalCnt)*100.0)/100.0;
    int cnt = 0;
    for (auto it = students_.rbegin(); it != students_.rend() && cnt < 8; ++it, ++cnt) {
        StudentReport r; r.student = *it;
        int mi = find_marks_idx(it->id);
        if (mi >= 0) { r.has_marks = true; r.marks = marks_[mi]; }
        d.recent_students.push_back(std::move(r));
    }
    return d;
}

} // namespace sams
