#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <algorithm>
#include <fstream>

#include "student_api.h"
#include "admin_storage.h"
#include <cctype>

// NOTE:
// This is a minimal HTTP server for local development.
// It supports only a small subset of HTTP needed for this project.
// Browser UI calls JSON-less form style parameters.
//
// Endpoints (query/body are simple key=value pairs):
//   GET  /list
//   GET  /student?id=1001
//   POST /add?id=...&name=...&course=...&gpa=...
//   POST /remove?id=...
//   POST /sort?kind=1
//   POST /filter/course?course=...
//   POST /filter/gpa?min=...&max=...
//   POST /save?path=...
//   POST /load?path=...
//
// Web pages:
//   GET /           -> web/index.html
//   GET /signup     -> web/signup.html
//   GET /login      -> web/login.html
//   GET /records    -> web/records.html (requires auth)
//
// Implementation uses only STL containers/algorithms for the data part.

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #pragma comment(lib, "Ws2_32.lib")
#else
  #include <sys/types.h>
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <unistd.h>
#endif

static void sendAll(int clientSock, const std::string& data) {
#ifdef _WIN32
    ::send(clientSock, data.c_str(), (int)data.size(), 0);
#else
    ::send(clientSock, data.c_str(), data.size(), 0);
#endif
}

static std::string urlDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') {
            out.push_back(' ');
        } else if (s[i] == '%' && i + 2 < s.size()) {
            auto hex = s.substr(i + 1, 2);
            char ch = static_cast<char>(std::strtol(hex.c_str(), nullptr, 16));
            out.push_back(ch);
            i += 2;
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

static std::map<std::string, std::string> parseQuery(const std::string& q) {
    // q: key=value&key2=value2
    std::map<std::string, std::string> params;
    size_t start = 0;
    while (start < q.size()) {
        size_t eq = q.find('=', start);
        if (eq == std::string::npos) break;
        size_t amp = q.find('&', eq + 1);
        if (amp == std::string::npos) amp = q.size();
        std::string key = urlDecode(q.substr(start, eq - start));
        std::string val = urlDecode(q.substr(eq + 1, amp - (eq + 1)));
        params[key] = val;
        start = amp + 1;
    }
    return params;
}

static void parseBodyToQuery(const std::string& body, std::map<std::string, std::string>& out) {
    // body is application/x-www-form-urlencoded: key=value&k2=v2
    // Minimal parsing; trims trailing CR/LF and ignores trailing junk.
    std::string b = body;

    while (!b.empty() && (b.back() == '\r' || b.back() == '\n' || b.back() == ' ' || b.back() == '\t')) {
        b.pop_back();
    }

    std::size_t lastAmp = b.find_last_of('&');
    if (lastAmp != std::string::npos) {
        std::size_t lastEq = b.find('=', lastAmp + 1);
        if (lastEq == std::string::npos) {
            b = b.substr(0, lastAmp);
        }
    }

    out = parseQuery(b);
}

static std::string jsonEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\\' || c == '"') {
            o.push_back('\\');
            o.push_back(c);
        } else if (c == '\n') {
            o += "\\n";
        } else if (c == '\r') {
            o += "\\r";
        } else if (c == '\t') {
            o += "\\t";
        } else {
            o.push_back(c);
        }
    }
    return o;
}

static std::string studentToJson(const Student& s) {
    std::ostringstream oss;
    oss << "{\"id\":" << s.id
        << ",\"name\":\"" << jsonEscape(s.name)
        << "\",\"course\":\"" << jsonEscape(s.course)
        << "\",\"gpa\":" << s.gpa
        << "}";
    return oss.str();
}

static std::string listToJson(const std::vector<Student>& students) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < students.size(); ++i) {
        if (i) oss << ',';
        oss << studentToJson(students[i]);
    }
    oss << "]";
    return oss.str();
}

static void sendJson(int clientSock, const std::string& body, int statusCode = 200) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << statusCode << " OK\r\n";
    hdr << "Content-Type: application/json; charset=utf-8\r\n";
    hdr << "Content-Length: " << body.size() << "\r\n";
    hdr << "Connection: close\r\n\r\n";
    sendAll(clientSock, hdr.str() + body);
}

static void sendError(int clientSock, int statusCode, const std::string& message) {
    std::ostringstream oss;
    oss << "{\"error\":\"" << jsonEscape(message) << "\"}";
    sendJson(clientSock, oss.str(), statusCode);
}

static bool saveToFile(const std::string& path, const std::vector<Student>& students) {
    std::ofstream out(path);
    if (!out) return false;
    for (const auto& s : students) {
        out << s.id << ',' << s.name << ',' << s.course << ',' << s.gpa << '\n';
    }
    return true;
}

static bool loadFromFile(const std::string& path,
                          std::vector<Student>& students,
                          std::map<int, std::size_t>& idToIndex) {
    std::ifstream in(path);
    if (!in) return false;
    students.clear();
    idToIndex.clear();

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string token;
        Student s;
        std::getline(ss, token, ','); s.id = std::stoi(token);
        std::getline(ss, s.name, ',');
        std::getline(ss, s.course, ',');
        std::getline(ss, token, ','); s.gpa = std::stod(token);
        student_api::addStudent(students, idToIndex, s);
    }
    return true;
}

static std::string getCookieValue(const std::string& cookieHeader, const std::string& key) {
    std::size_t start = 0;
    while (start < cookieHeader.size()) {
        std::size_t end = cookieHeader.find(';', start);
        if (end == std::string::npos) end = cookieHeader.size();
        std::string part = cookieHeader.substr(start, end - start);

        while (!part.empty() && (part.front() == ' ' || part.front() == '\t')) part.erase(part.begin());
        while (!part.empty() && (part.back() == ' ' || part.back() == '\t')) part.pop_back();

        std::size_t eq = part.find('=');
        if (eq != std::string::npos) {
            std::string k = part.substr(0, eq);
            std::string v = part.substr(eq + 1);
            if (k == key) return v;
        }
        start = end + 1;
    }
    return "";
}

static bool isValidAdminPassword(const std::string& pw) {
    // min 8 chars, at least one alphabet + one digit
    if (pw.size() < 8) return false;
    bool hasAlpha = false;
    bool hasDigit = false;
    for (char c : pw) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) hasAlpha = true;
        if (c >= '0' && c <= '9') hasDigit = true;
    }
    return hasAlpha && hasDigit;
}

// in-memory session map (runtime demo)
static std::map<std::string, std::string> s_sessionToUsername;

static std::string newSessionId() {
    std::ostringstream oss;
    oss << "sess_" << reinterpret_cast<unsigned long long>(&oss);
    return oss.str();
}

static std::string extractHeaderValue(const std::string& req, const std::string& headerName) {
    std::string needle = headerName + ":";
    std::size_t pos = req.find(needle);
    if (pos == std::string::npos) return "";

    std::size_t start = pos + needle.size();
    while (start < req.size() && (req[start] == ' ' || req[start] == '\t')) start++;

    std::size_t end = req.find("\r\n", start);
    if (end == std::string::npos) end = req.size();

    return req.substr(start, end - start);
}

static bool isAuthedAdmin(const std::string& req) {
    std::string cookie = extractHeaderValue(req, "Cookie");
    if (cookie.empty()) return false;
    std::string sess = getCookieValue(cookie, "session");
    if (sess.empty()) return false;
    return s_sessionToUsername.find(sess) != s_sessionToUsername.end();
}

static void sendJsonWithCookie(int clientSock,
                                 const std::string& body,
                                 int statusCode,
                                 const std::string& setCookieHeader) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << statusCode << " OK\r\n";
    hdr << "Content-Type: application/json; charset=utf-8\r\n";
    hdr << "Content-Length: " << body.size() << "\r\n";
    hdr << "Connection: close\r\n";
    if (!setCookieHeader.empty()) {
        hdr << "Set-Cookie: " << setCookieHeader << "\r\n";
    }
    hdr << "\r\n";
    sendAll(clientSock, hdr.str() + body);
}

static void sendUnauthorized(int clientSock, const std::string& message) {
    std::ostringstream hdr;
    std::string body = std::string("{\"error\":\"") + jsonEscape(message) + "\"}";
    hdr << "HTTP/1.1 401 Unauthorized\r\n";
    hdr << "Content-Type: application/json; charset=utf-8\r\n";
    hdr << "Content-Length: " << body.size() << "\r\n";
    hdr << "Connection: close\r\n\r\n";
    sendAll(clientSock, hdr.str() + body);
}

static void serveHtmlFile(int clientSock, const std::string& filePath) {
    std::ifstream html(filePath.c_str());
    if (!html) {
        sendError(clientSock, 500, filePath + " not found");
        return;
    }

    std::ostringstream ss;
    ss << html.rdbuf();
    std::string body = ss.str();

    std::ostringstream hdr;
    hdr << "HTTP/1.1 200 OK\r\n";
    hdr << "Content-Type: text/html; charset=utf-8\r\n";
    hdr << "Content-Length: " << body.size() << "\r\n";
    hdr << "Connection: close\r\n\r\n";
    sendAll(clientSock, hdr.str() + body);
}

static void handleClient(int clientSock,
                          std::vector<Student>& students,
                          std::map<int, std::size_t>& idToIndex,
                          std::vector<AdminUser>& admins) {
    char buffer[8192];

#ifdef _WIN32
    int received = recv(clientSock, buffer, sizeof(buffer) - 1, 0);
#else
    int received = recv(clientSock, buffer, sizeof(buffer) - 1, 0);
#endif
    if (received <= 0) return;
    buffer[received] = 0;

    std::string req(buffer);

    // First line: METHOD PATH HTTP/1.1
    std::istringstream iss(req);
    std::string method, fullPath, httpVersion;
    iss >> method >> fullPath >> httpVersion;

    // Separate path and query
    std::string path = fullPath;
    std::string query;
    size_t qpos = fullPath.find('?');
    if (qpos != std::string::npos) {
        path = fullPath.substr(0, qpos);
        query = fullPath.substr(qpos + 1);
    }

    // body after double CRLF
    std::string body;
    size_t headerEnd = req.find("\r\n\r\n");
    if (headerEnd != std::string::npos) {
        body = req.substr(headerEnd + 4);
    }

    std::map<std::string, std::string> params;
    if (!query.empty()) params = parseQuery(query);
    if (method == "POST" && !body.empty()) {
        std::map<std::string, std::string> bp;
        parseBodyToQuery(body, bp);
        for (auto& kv : bp) params[kv.first] = kv.second;
    }

    std::cout << "REQ " << method << " " << path << "\n";

    bool authed = isAuthedAdmin(req);

    // Admin signup/login/logout
    if (path == "/admin/signup" && method == "POST") {
        if (!params.count("username") || !params.count("password")) {
            sendError(clientSock, 400, "Missing username/password");
            return;
        }
        std::string username = params["username"];
        std::string password = params["password"];

        if (username.empty()) { sendError(clientSock, 400, "Missing username"); return; }
        if (!isValidAdminPassword(password)) {
            sendError(clientSock, 400, "Password must be minimum 8 chars and contain at least one letter and one number");
            return;
        }

        for (const auto& a : admins) {
            if (a.username == username) {
                sendError(clientSock, 409, "Username already exists");
                return;
            }
        }

        AdminUser u;
        u.username = username;
        u.passwordHash = admin_storage::simpleHash(password);
        admins.push_back(u);
        (void)admin_storage::save("admin_users.txt", admins);
        sendJson(clientSock, "{\"ok\":true}");
        return;
    }

    if (path == "/admin/login" && method == "POST") {
        if (!params.count("username") || !params.count("password")) {
            sendError(clientSock, 400, "Missing username/password");
            return;
        }
        std::string username = params["username"];
        std::string password = params["password"];

        std::string hash = admin_storage::simpleHash(password);
        bool ok = false;
        for (const auto& a : admins) {
            if (a.username == username && a.passwordHash == hash) {
                ok = true;
                break;
            }
        }
        if (!ok) {
            sendUnauthorized(clientSock, "Invalid username or password");
            return;
        }

        std::string sess = newSessionId();
        s_sessionToUsername[sess] = username;
        sendJsonWithCookie(clientSock, "{\"ok\":true}", 200, "session=" + sess + "; Path=/; HttpOnly");
        return;
    }

    if (path == "/admin/logout" && method == "POST") {
        std::string cookie = extractHeaderValue(req, "Cookie");
        std::string sess = getCookieValue(cookie, "session");
        if (!sess.empty()) {
            s_sessionToUsername.erase(sess);
        }
        sendJsonWithCookie(clientSock, "{\"ok\":true}", 200, "session=; Path=/; HttpOnly; Max-Age=0");
        return;
    }

    // Web pages
    if (method == "GET" && path == "/") {
        serveHtmlFile(clientSock, "web/index.html");
        return;
    }

    if (method == "GET" && path == "/signup") {
        serveHtmlFile(clientSock, "web/signup.html");
        return;
    }

    if (method == "GET" && path == "/login") {
        serveHtmlFile(clientSock, "web/login.html");
        return;
    }

    if (method == "GET" && path == "/records") {
        if (!authed) {
            // UI expects JSON errors; keep consistent
            sendUnauthorized(clientSock, "Login required");
            return;
        }
        serveHtmlFile(clientSock, "web/records.html");
        return;
    }

    // Student JSON API
    if (method == "GET" && path == "/list") {
        sendJson(clientSock, listToJson(students));
        return;
    }

    if (method == "POST" && path == "/list") {
        sendJson(clientSock, listToJson(students));
        return;
    }

    if (path == "/student") {
        auto it = params.find("id");
        if (it == params.end()) { sendError(clientSock, 400, "Missing id"); return; }
        int id = std::stoi(it->second);
        Student out;
        if (student_api::getStudentById(students, idToIndex, id, out)) {
            sendJson(clientSock, studentToJson(out));
        } else {
            sendError(clientSock, 404, "Student not found");
        }
        return;
    }

    if (path == "/add" && method == "POST") {
        Student s;
        if (!params.count("id") || !params.count("name") || !params.count("course") || !params.count("gpa")) {
            sendError(clientSock, 400, "Missing parameters for add");
            return;
        }
        s.id = std::stoi(params["id"]);
        s.name = params["name"];
        s.course = params["course"];
        s.gpa = std::stod(params["gpa"]);

        if (authed && student_api::addStudent(students, idToIndex, s)) {
            sendJson(clientSock, "{\"ok\":true}");
        } else if (!authed) {
            sendUnauthorized(clientSock, "Login required");
        } else {
            sendError(clientSock, 409, "Duplicate id");
        }
        return;
    }

    if (path == "/remove" && method == "POST") {
        if (!params.count("id")) { sendError(clientSock, 400, "Missing id"); return; }
        int id = std::stoi(params["id"]);

        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }

        if (student_api::removeStudentById(students, idToIndex, id)) {
            sendJson(clientSock, "{\"ok\":true}");
        } else {
            sendError(clientSock, 404, "Student not found");
        }
        return;
    }

    if (path == "/sort" && method == "POST") {
        if (!params.count("kind")) { sendError(clientSock, 400, "Missing kind"); return; }
        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }

        int kind = std::stoi(params["kind"]);
        student_api::sortStudents(students, kind);
        idToIndex.clear();
        for (std::size_t i = 0; i < students.size(); ++i) idToIndex[students[i].id] = i;
        sendJson(clientSock, "{\"ok\":true}");
        return;
    }

    if (path == "/filter/course" && method == "POST") {
        if (!params.count("course")) { sendError(clientSock, 400, "Missing course"); return; }
        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }
        auto res = student_api::filterByCourse(students, params["course"]);
        sendJson(clientSock, listToJson(res));
        return;
    }

    if (path == "/filter/gpa" && method == "POST") {
        if (!params.count("min") || !params.count("max")) { sendError(clientSock, 400, "Missing min/max"); return; }
        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }
        double mn = std::stod(params["min"]);
        double mx = std::stod(params["max"]);
        auto res = student_api::filterByGpaRange(students, mn, mx);
        sendJson(clientSock, listToJson(res));
        return;
    }

    if (path == "/save" && method == "POST") {
        if (!params.count("path")) { sendError(clientSock, 400, "Missing path"); return; }
        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }
        bool ok = saveToFile(params["path"], students);
        if (ok) sendJson(clientSock, "{\"ok\":true}");
        else sendError(clientSock, 500, "Save failed");
        return;
    }

    if (path == "/load" && method == "POST") {
        if (!params.count("path")) { sendError(clientSock, 400, "Missing path"); return; }
        if (!authed) {
            sendUnauthorized(clientSock, "Login required");
            return;
        }
        bool ok = loadFromFile(params["path"], students, idToIndex);
        if (ok) sendJson(clientSock, "{\"ok\":true}");
        else sendError(clientSock, 500, "Load failed");
        return;
    }

    sendError(clientSock, 404, "Endpoint not found");
}

int main() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }
#endif

    std::vector<Student> students;
    std::map<int, std::size_t> idToIndex;

    // seed
    student_api::addStudent(students, idToIndex, Student{1001, "Alice", "Math", 3.75});
    student_api::addStudent(students, idToIndex, Student{1002, "Bob", "CS", 3.90});
    student_api::addStudent(students, idToIndex, Student{1003, "Chloe", "Physics", 3.40});

    int port = 8080;

    int serverSock = (int)socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (serverSock < 0) {
        std::cerr << "socket() failed\n";
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((u_short)port);

    int opt = 1;
#ifdef _WIN32
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    if (bind(serverSock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "bind() failed (port maybe in use)\n";
        return 1;
    }

    if (listen(serverSock, 10) < 0) {
        std::cerr << "listen() failed\n";
        return 1;
    }

    std::cout << "StudentRecordManagementSystem web server running:\n";
    std::cout << "  http://localhost:" << port << "\n";
    std::cout << "UI expects JSON endpoints on /list, /student, /add, /remove, /sort, /filter/*\n";
    std::cout << "Pages: /signup, /login, /records\n";

    std::vector<AdminUser> admins;
    (void)admin_storage::load("admin_users.txt", admins);

    while (true) {
        sockaddr_in clientAddr{};
#ifdef _WIN32
        int clientLen = sizeof(clientAddr);
        int clientSock = accept(serverSock, (sockaddr*)&clientAddr, &clientLen);
#else
        socklen_t clientLen = sizeof(clientAddr);
        int clientSock = accept(serverSock, (sockaddr*)&clientAddr, &clientLen);
#endif
        if (clientSock < 0) continue;
        handleClient(clientSock, students, idToIndex, admins);

#ifdef _WIN32
        closesocket(clientSock);
#else
        close(clientSock);
#endif
    }

#ifdef _WIN32
    closesocket(serverSock);
    WSACleanup();
#else
    close(serverSock);
#endif

    return 0;
}

