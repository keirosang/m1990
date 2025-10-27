#pragma once

#include <memory>
#include <string>

namespace agent {

class HttpClient {
 public:
  virtual ~HttpClient() = default;
  virtual bool postJson(const std::string& url,
                        const std::string& body,
                        const std::string& authToken,
                        bool verifyTLS,
                        std::string& error) = 0;
};

std::unique_ptr<HttpClient> createHttpClient();

}  // namespace agent
