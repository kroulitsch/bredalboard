#ifndef BREDALBOARD_PARSER_HH
#define BREDALBOARD_PARSER_HH

#include <string>

std::string trim(const std::string& s);
std::string strip_comment(const std::string& s);
bool starts_with(const std::string& s, const std::string& prefix);

void load_bred_file(const std::string& filepath);

#endif