#include "agent/base64.h"

namespace agent {

namespace {
const char kEncodingTable[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

std::string base64Encode(const std::vector<unsigned char>& input) {
  if (input.empty()) {
    return std::string();
  }

  std::string output;
  output.reserve(((input.size() + 2) / 3) * 4);

  std::size_t i = 0;
  while (i + 2 < input.size()) {
    unsigned char b0 = input[i++];
    unsigned char b1 = input[i++];
    unsigned char b2 = input[i++];

    output.push_back(kEncodingTable[(b0 & 0xfc) >> 2]);
    output.push_back(kEncodingTable[((b0 & 0x03) << 4) | ((b1 & 0xf0) >> 4)]);
    output.push_back(kEncodingTable[((b1 & 0x0f) << 2) | ((b2 & 0xc0) >> 6)]);
    output.push_back(kEncodingTable[b2 & 0x3f]);
  }

  std::size_t remaining = input.size() - i;
  if (remaining == 1) {
    unsigned char b0 = input[i];
    output.push_back(kEncodingTable[(b0 & 0xfc) >> 2]);
    output.push_back(kEncodingTable[(b0 & 0x03) << 4]);
    output.push_back('=');
    output.push_back('=');
  } else if (remaining == 2) {
    unsigned char b0 = input[i++];
    unsigned char b1 = input[i];
    output.push_back(kEncodingTable[(b0 & 0xfc) >> 2]);
    output.push_back(kEncodingTable[((b0 & 0x03) << 4) | ((b1 & 0xf0) >> 4)]);
    output.push_back(kEncodingTable[(b1 & 0x0f) << 2]);
    output.push_back('=');
  }

  return output;
}

std::string base64Encode(const std::string& input) {
  return base64Encode(std::vector<unsigned char>(input.begin(), input.end()));
}

}  // namespace agent
