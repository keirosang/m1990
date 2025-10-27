#ifdef _WIN32

#include "agent/http_client.h"

#include <windows.h>
#include <winhttp.h>

#include <memory>
#include <sstream>
#include <string>

namespace agent {

namespace {
std::wstring utf8ToWide(const std::string& input) {
  if (input.empty()) {
    return std::wstring();
  }
  int required = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0);
  if (required <= 0) {
    return std::wstring();
  }
  std::wstring output(static_cast<std::size_t>(required), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), required);
  return output;
}

std::string wideToUtf8(const std::wstring& input) {
  if (input.empty()) {
    return std::string();
  }
  int required = WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), nullptr, 0, nullptr, nullptr);
  if (required <= 0) {
    return std::string();
  }
  std::string output(static_cast<std::size_t>(required), '\0');
  WideCharToMultiByte(CP_UTF8, 0, input.c_str(), static_cast<int>(input.size()), output.data(), required, nullptr, nullptr);
  return output;
}

std::string windowsErrorToString(DWORD errorCode) {
  LPWSTR buffer = nullptr;
  DWORD size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                  FORMAT_MESSAGE_IGNORE_INSERTS,
                              nullptr, errorCode, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);

  std::ostringstream oss;
  oss << "WinHTTP error " << errorCode;
  if (size && buffer) {
    std::wstring message(buffer, size);
    LocalFree(buffer);
    // Trim trailing whitespace
    while (!message.empty() && (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ')) {
      message.pop_back();
    }
    oss << ": " << wideToUtf8(message);
  }
  return oss.str();
}

std::wstring buildPath(const URL_COMPONENTSW& components) {
  std::wstring path;
  if (components.lpszUrlPath && components.dwUrlPathLength > 0) {
    path.assign(components.lpszUrlPath, components.dwUrlPathLength);
  }
  if (components.lpszExtraInfo && components.dwExtraInfoLength > 0) {
    path.append(components.lpszExtraInfo, components.dwExtraInfoLength);
  }
  if (path.empty()) {
    path = L"/";
  }
  return path;
}

class HttpClientWindows : public HttpClient {
 public:
  bool postJson(const std::string& url,
                const std::string& body,
                const std::string& authToken,
                bool verifyTLS,
                std::string& error) override {
    std::wstring wideUrl = utf8ToWide(url);
    if (wideUrl.empty()) {
      error = "Invalid URL";
      return false;
    }

    URL_COMPONENTSW components{};
    components.dwStructSize = sizeof(components);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);

    std::wstring mutableUrl = wideUrl;
    if (!WinHttpCrackUrl(mutableUrl.data(), static_cast<DWORD>(mutableUrl.size()), 0, &components)) {
      error = windowsErrorToString(GetLastError());
      return false;
    }

    std::wstring host(components.lpszHostName, components.dwHostNameLength);
    std::wstring path = buildPath(components);

    HINTERNET session = WinHttpOpen(L"load-agent/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
      error = windowsErrorToString(GetLastError());
      return false;
    }

    WinHttpSetTimeouts(session, 5000, 5000, 10000, 10000);

    HINTERNET connection = WinHttpConnect(session, host.c_str(), components.nPort, 0);
    if (!connection) {
      error = windowsErrorToString(GetLastError());
      WinHttpCloseHandle(session);
      return false;
    }

    DWORD flags = 0;
    if (components.nScheme == INTERNET_SCHEME_HTTPS) {
      flags |= WINHTTP_FLAG_SECURE;
    }

    HINTERNET request = WinHttpOpenRequest(connection, L"POST", path.c_str(), nullptr,
                                           WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           flags);
    if (!request) {
      error = windowsErrorToString(GetLastError());
      WinHttpCloseHandle(connection);
      WinHttpCloseHandle(session);
      return false;
    }

    if (!verifyTLS) {
      DWORD securityFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                            SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
      WinHttpSetOption(request, WINHTTP_OPTION_SECURITY_FLAGS, &securityFlags, sizeof(securityFlags));
    }

    WinHttpAddRequestHeaders(request, L"Content-Type: application/json", -1,
                             WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

    if (!authToken.empty()) {
      std::wstring header = L"Authorization: Bearer " + utf8ToWide(authToken);
      WinHttpAddRequestHeaders(request, header.c_str(), -1,
                               WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                            static_cast<DWORD>(body.size()), 0)) {
      error = windowsErrorToString(GetLastError());
      WinHttpCloseHandle(request);
      WinHttpCloseHandle(connection);
      WinHttpCloseHandle(session);
      return false;
    }

    if (!WinHttpReceiveResponse(request, nullptr)) {
      error = windowsErrorToString(GetLastError());
      WinHttpCloseHandle(request);
      WinHttpCloseHandle(connection);
      WinHttpCloseHandle(session);
      return false;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (!WinHttpQueryHeaders(request,
                             WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize,
                             WINHTTP_NO_HEADER_INDEX)) {
      error = windowsErrorToString(GetLastError());
      WinHttpCloseHandle(request);
      WinHttpCloseHandle(connection);
      WinHttpCloseHandle(session);
      return false;
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);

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
  return std::make_unique<HttpClientWindows>();
}

}  // namespace agent

#endif  // _WIN32
