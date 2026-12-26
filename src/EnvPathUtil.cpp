#include <EnvPathUtil.h>

#include <stdexcept>
#include <cstring>
#include <cstdio>
#include <climits>
#ifndef _WIN32
#include <unistd.h>
#include <pwd.h>
#endif

#ifdef __APPLE__
#include <sys/param.h>
#include <mach-o/dyld.h>
#endif
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#endif

std::string EnvPathUtil::getAppDir() {
#ifdef _WIN32
    char buf[MAX_PATH];
    DWORD size = GetModuleFileNameA(nullptr, buf, sizeof(buf));
    if (size == 0 || size >= sizeof(buf))
        return std::string();
    char* dirs = strrchr(buf, '\\');
    if (dirs == nullptr)
        dirs = strrchr(buf, '/');
    if (dirs != nullptr)
        dirs[0] = '\0';
    return std::string(buf);
#elif defined(__APPLE__)
    char buf[MAXPATHLEN];
    char tbuf[MAXPATHLEN];
    uint32_t size = sizeof(tbuf) - 1;
    if (_NSGetExecutablePath(tbuf, &size) || size <= 0)
        return std::string();
    if (!realpath(tbuf, buf))
        return std::string();
    size = strlen(buf);
    buf[size] = '\0';
    char* dirs = strrchr(buf, '/');
    if (dirs != nullptr)
        dirs[0] = '\0';
    return std::string(buf);
#else
    char buf[PATH_MAX];
    ssize_t size = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (size <= 0)
        return std::string();
    buf[size] = '\0';
    char* dirs = strrchr(buf, '/');
    if (dirs != nullptr)
        dirs[0] = '\0';
    return std::string(buf);
#endif
}

std::string EnvPathUtil::getWorkingDir() {
    char _cwd[256];
    getcwd(_cwd, 256);
    return std::string(_cwd);
}

std::string EnvPathUtil::getHomeDir() {
#ifdef _WIN32
    if (const char* env = getenv("USERPROFILE"))
        return env;
    std::string drive = getenv("HOMEDRIVE") ? getenv("HOMEDRIVE") : "";
    std::string path = getenv("HOMEPATH") ? getenv("HOMEPATH") : "";
    if (!drive.empty() && !path.empty())
        return drive + path;
    return "";
#else
    char* env = getenv("HOME");
    if (env != nullptr)
        return env;

    struct passwd pwd;
    long int bufsize = sysconf(_SC_GETPW_R_SIZE_MAX);
    if (bufsize == -1)
        bufsize = 16384;
    char* buf = new char[bufsize];
    struct passwd *result;
    getpwuid_r(getuid(), &pwd, buf, (size_t) bufsize, &result);
    if (result == nullptr) {
        delete[] buf;
        throw std::runtime_error("getpwuid failed");
    }
    std::string ret(result->pw_dir);
    delete[] buf;
    return ret;
#endif
}

#ifndef __APPLE__
std::string EnvPathUtil::getDataHome() {
#ifdef _WIN32
    if (const char* env = getenv("LOCALAPPDATA"))
        return env;
    return getHomeDir() + "\\AppData\\Local";
#else
    char* env = getenv("XDG_DATA_HOME");
    if (env != nullptr)
        return env;
    return getHomeDir() + "/.local/share";
#endif
}
#endif

bool EnvPathUtil::findInPath(std::string const& what, std::string& result, const char* path, const char* cwd) {
#ifdef _WIN32
    const char pathSep = ';';
    const char dirSep = '\\';
#else
    const char pathSep = ':';
    const char dirSep = '/';
#endif
    if (path == nullptr) {
        path = getenv("PATH");
        if (path == nullptr || strlen(path) == 0)
            path = "/bin:/usr/bin";
    }
    size_t cwdLen = cwd == nullptr ? 0 : strlen(cwd);
    bool willAppendSlashCwd = cwdLen == 0 ? false : cwd[cwdLen -1] != dirSep;
    size_t cwdWithSlashLen = cwdLen + (willAppendSlashCwd ? 1 : 0);

    std::string buf;
    while (path != nullptr) {
        const char* pathn = strchr(path, pathSep);
        size_t len = (pathn - path);
        if (pathn == nullptr)
            len = strlen(path);
        bool isAbsolute = len != 0 && (path[0] == '/' || path[0] == '\\' ||
                                       (len >= 2 && path[1] == ':'));
        bool willPrefixWithCwd = len == 0 || !isAbsolute;
        bool willReplaceWithDot = len == 0 && cwdLen == 0;
        bool willAppendSlash = (willReplaceWithDot ? true : (len != 0 && path[len - 1] != dirSep));
        buf.resize((willPrefixWithCwd ? cwdWithSlashLen : 0) + (willReplaceWithDot ? 1 : len) +
                           (willAppendSlash ? 1 : 0) + what.size());
        size_t o = 0;
        if (willPrefixWithCwd) {
            memcpy(&buf[o], cwd, cwdLen);
            o += cwdLen;
            if (willAppendSlashCwd)
                buf[o++] = dirSep;
        }
        if (willReplaceWithDot) {
            buf[o++] = '.';
        } else {
            memcpy(&buf[o], path, len);
            o += len;
        }
        if (willAppendSlash)
            buf[o++] = dirSep;
        memcpy(&buf[o], what.data(), what.size());
#ifdef _WIN32
        if (access(buf.c_str(), F_OK) == 0) {
#else
        if (access(buf.c_str(), X_OK) == 0) {
#endif
            result = std::move(buf);
            return true;
        }
        path = pathn;
        if (path)
            path++;
    }
    return false;
}
