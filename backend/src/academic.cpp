#include "academic.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace sams {

std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace((unsigned char)s[b])) ++b;
    while (e > b && std::isspace((unsigned char)s[e-1])) --e;
    return s.substr(b, e - b);
}

std::string to_lower(const std::string& s) {
    std::string o = s;
    std::transform(o.begin(), o.end(), o.begin(), [](unsigned char c){ return (char)std::tolower(c); });
    return o;
}

std::string current_timestamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

ValidationResult validate_student(const Student& st) {
    auto id  = trim(st.id);
    auto nm  = trim(st.name);
    auto dep = trim(st.department);
    auto con = trim(st.contact);

    if (id.size() < 2 || id.size() > 24)
        return {false, "Student ID must be 2-24 characters."};
    for (unsigned char c : id)
        if (!std::isalnum(c) && c != '-' && c != '_')
            return {false, "Student ID may only contain letters, digits, '-' or '_'."};

    if (nm.size() < 2 || nm.size() > 80)
        return {false, "Student Name must be 2-80 characters."};
    bool hasAlpha = false;
    for (unsigned char c : nm) {
        if (std::isalpha(c)) { hasAlpha = true; }
        else if (!std::isspace(c) && c != '.' && c != '-' && c != '\'')
            return {false, "Student Name contains invalid characters."};
    }
    if (!hasAlpha) return {false, "Student Name must include letters."};

    if (dep.size() < 2 || dep.size() > 60)
        return {false, "Department must be 2-60 characters."};

    if (st.year < 1 || st.year > 4)
        return {false, "Year of Study must be 1-4."};

    int digits = 0;
    for (size_t i = 0; i < con.size(); ++i) {
        unsigned char c = (unsigned char)con[i];
        if (std::isdigit(c)) ++digits;
        else if (c == '+' && i == 0) continue;
        else if (c == ' ' || c == '-' || c == '(' || c == ')') continue;
        else return {false, "Contact Number contains invalid characters."};
    }
    if (digits < 10 || digits > 15)
        return {false, "Contact Number must have 10-15 digits."};

    return {true, ""};
}

ValidationResult validate_marks(const double subjects[TOTAL_SUBJECTS]) {
    for (int i = 0; i < TOTAL_SUBJECTS; ++i) {
        if (std::isnan(subjects[i]) || std::isinf(subjects[i]) ||
            subjects[i] < 0.0 || subjects[i] > 100.0)
            return {false, "Subject " + std::to_string(i+1) + " marks must be 0-100."};
    }
    return {true, ""};
}

std::string assign_grade(double pct, bool all_passed) {
    if (!all_passed) return "F";
    if (pct >= 90.0) return "A+";
    if (pct >= 80.0) return "A";
    if (pct >= 70.0) return "B";
    if (pct >= 60.0) return "C";
    if (pct >= 50.0) return "D";
    if (pct >= 40.0) return "E";
    return "F";
}

void calculate_academic_result(MarksRecord& r) {
    double sum = 0.0;
    bool   allPassed = true;
    for (int i = 0; i < TOTAL_SUBJECTS; ++i) {
        r.subjects[i] = std::round(r.subjects[i] * 100.0) / 100.0;
        sum += r.subjects[i];
        if (r.subjects[i] < PASSING_MARKS_PER_SUBJECT) allPassed = false;
    }
    r.total      = std::round(sum * 100.0) / 100.0;
    r.average    = std::round((sum / TOTAL_SUBJECTS) * 100.0) / 100.0;
    r.percentage = std::round(((sum / TOTAL_MAX_MARKS) * 100.0) * 100.0) / 100.0;
    r.status     = allPassed ? "Pass" : "Fail";
    r.grade      = assign_grade(r.percentage, allPassed);
}

} // namespace sams
