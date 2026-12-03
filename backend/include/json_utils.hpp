#ifndef JSON_UTILS_HPP
#define JSON_UTILS_HPP

#include "models.hpp"
#include <map>
#include <string>

namespace sams {

std::string json_escape(const std::string& s);
std::string json_num(double v);

bool parse_flat_json(const std::string& body, std::map<std::string, std::string>& out);

std::string student_to_json(const Student& s);
std::string marks_to_json(const MarksRecord& m);
std::string report_to_json(const StudentReport& r);
std::string dashboard_to_json(const DashboardSummary& d);
std::string error_json(const std::string& msg);
std::string message_json(const std::string& msg);

} // namespace sams
#endif // JSON_UTILS_HPP
