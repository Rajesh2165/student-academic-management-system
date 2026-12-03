#ifndef STORAGE_HPP
#define STORAGE_HPP

#include "models.hpp"
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace sams {

class StorageManager {
public:
    explicit StorageManager(const std::string& data_dir);

    bool initialize();

    // Students CRUD
    std::vector<Student>      get_all_students();
    std::optional<Student>    get_student(const std::string& id);
    ServiceResult             add_student(Student s, Student& out);
    ServiceResult             update_student(const std::string& id, Student updated, Student& out);
    ServiceResult             delete_student(const std::string& id);

    // Marks
    ServiceResult             save_marks(const std::string& student_id,
                                         const std::string& expected_name,
                                         const double subjects[TOTAL_SUBJECTS],
                                         MarksRecord& out);
    ServiceResult             delete_marks(const std::string& student_id);
    std::vector<MarksRecord>  get_all_marks();

    // Reports & Dashboard
    std::optional<StudentReport>    get_student_report(const std::string& id);
    std::vector<StudentReport>      get_class_reports(const std::string& query = "");
    DashboardSummary                get_dashboard_summary();

private:
    std::string          data_dir_;
    std::string          students_file_;
    std::string          marks_file_;
    std::mutex           mutex_;
    std::vector<Student>      students_;
    std::vector<MarksRecord>  marks_;

    bool load_students();
    bool load_marks();
    bool persist_students();
    bool persist_marks();
    int  find_student_idx(const std::string& id) const;
    int  find_marks_idx(const std::string& student_id) const;
};

} // namespace sams
#endif // STORAGE_HPP
