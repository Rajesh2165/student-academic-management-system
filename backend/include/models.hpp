#ifndef MODELS_HPP
#define MODELS_HPP

#include <string>
#include <vector>

namespace sams {

constexpr int    TOTAL_SUBJECTS              = 5;
constexpr double PASSING_MARKS_PER_SUBJECT   = 40.0;
constexpr double MAX_MARKS_PER_SUBJECT       = 100.0;
constexpr double TOTAL_MAX_MARKS             = TOTAL_SUBJECTS * MAX_MARKS_PER_SUBJECT;

struct Student {
    std::string id;
    std::string name;
    std::string department;
    int         year       = 1;
    std::string contact;
    std::string created_at;
};

struct MarksRecord {
    std::string student_id;
    double      subjects[TOTAL_SUBJECTS] = {};
    double      total      = 0.0;
    double      average    = 0.0;
    double      percentage = 0.0;
    std::string grade      = "F";
    std::string status     = "Fail";   // "Pass" or "Fail"
    std::string updated_at;
};

struct StudentReport {
    Student     student;
    bool        has_marks = false;
    MarksRecord marks;
};

struct DashboardSummary {
    int    total_students          = 0;
    int    total_subjects          = TOTAL_SUBJECTS;
    int    passed_students         = 0;
    int    failed_students         = 0;
    int    pending_students        = 0;
    double class_average_pct       = 0.0;
    double passing_marks_rule      = PASSING_MARKS_PER_SUBJECT;
    std::vector<StudentReport> recent_students;
};

struct ValidationResult {
    bool        valid = true;
    std::string error;
};

struct ServiceResult {
    bool        ok          = false;
    int         status_code = 200;
    std::string message;
};

} // namespace sams
#endif // MODELS_HPP
