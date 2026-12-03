#ifndef ACADEMIC_HPP
#define ACADEMIC_HPP

#include "models.hpp"
#include <string>

namespace sams {

std::string        trim(const std::string& s);
std::string        to_lower(const std::string& s);
std::string        current_timestamp();

ValidationResult   validate_student(const Student& s);
ValidationResult   validate_marks(const double subjects[TOTAL_SUBJECTS]);

// All academic calculations happen here in C++ (not in JS)
void               calculate_academic_result(MarksRecord& r);
std::string        assign_grade(double percentage, bool all_passed);

} // namespace sams
#endif // ACADEMIC_HPP
