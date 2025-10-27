#ifndef _WIN32

#include "agent/http_client.h"

#include <curl/curl.h>

#include <memory>
#include <sstream>
#include <string>

namespace agent {

namespace {
class CurlGlobalState {
 public:
  CurlGlobalState() { curl_global_init(CURL_GLOBAL_DEFAULT); }
  ~CurlGlobalState() { curl_global_cleanup(); }
};

CurlGlobalState& globalState() {
  static CurlGlobalState instance;
  return instance;
}

size_t discardResponse(void* ptr, size_t size, size_t nmemb, void* userdata) {
  (void)ptr;
  (void)userdata;
  return size * nmemb;
}

class HttpClientLinux : public HttpClient {
 public:
  HttpClientLinux() { globalState(); }

  bool postJson(const std::string& url,
                const std::string& body,
                const std::string& authToken,
                bool verifyTLS,
                std::string& error) override {
    CURL* handle = curl_easy_init();
    if (!handle) {
      error = "Unable to initialise CURL handle";
      return false;
    }

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (!authToken.empty()) {
      std::string header = "Authorization: Bearer " + authToken;
      headers = curl_slist_append(headers, header.c_str());
    }

    curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
    curl_easy_setopt(handle, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(handle, CURLOPT_POST, 1L);
    curl_easy_setopt(handle, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(handle, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(handle, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(handle, CURLOPT_USERAGENT, "load-agent/1.0");
    curl_easy_setopt(handle, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, discardResponse);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);

    if (!verifyTLS) {
      curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 0L);
      curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 0L);
    } else {
      curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 1L);
      curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 2L);
    }

    CURLcode code = curl_easy_perform(handle);

    long statusCode = 0;
    if (code == CURLE_OK) {
      CURLcode infoCode = curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &statusCode);
      if (infoCode != CURLE_OK) {
        code = infoCode;
      }
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(handle);

    if (code != CURLE_OK) {
      std::ostringstream oss;
      oss << "CURL error: " << curl_easy_strerror(code);
      error = oss.str();
      return false;
    }

    if (statusCode < 200 || statusCode >= 300) {
      std::ostringstream oss;
      oss << "HTTP status " << statusCode;
      error = oss.str();
      return false;
    }

    return true;
  }
};
}  // namespace

std::unique_ptr<HttpClient> createHttpClient() {
  return std::make_unique<HttpClientLinux>();
}

}  // namespace agent

#endif  // _WIN32
