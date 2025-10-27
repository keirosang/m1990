#pragma once

#include <string>
#include <vector>

namespace agent {

std::string base64Encode(const std::string& input);
std::string base64Encode(const std::vector<unsigned char>& input);

}  // namespace agent
