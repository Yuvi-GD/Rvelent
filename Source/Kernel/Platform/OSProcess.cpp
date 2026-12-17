#include "Kernel/Platform/OSProcess.h"

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <shlobj.h>
#else
    #include <dlfcn.h>
    #include <unistd.h>

    #include <cstdlib>
#endif

namespace Rvelent {

#if defined(_WIN32)
    namespace {
        std::string FormatWinError(DWORD errCode) {
            if (errCode == 0) {
                return "Unknown error";
            }
            LPSTR buf = nullptr;
            const DWORD len = FormatMessageA(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr, errCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                reinterpret_cast<LPSTR>(&buf), 0, nullptr);
            std::string msg = (len && buf) ? std::string(buf, len) : ("Win32 error " + std::to_string(errCode));
            if (buf) {
                LocalFree(buf);
            }
            while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r')) {
                msg.pop_back();
            }
            return msg;
        }

        std::wstring QuoteArg(const std::wstring& s) {
            std::wstring out = L"\"";
            for (wchar_t c : s) {
                if (c == L'"') out += L"\\\"";
                else out += c;
            }
            out += L"\"";
            return out;
        }
    }
#endif

    bool DynamicLibrary::Load(const std::filesystem::path& path, std::string& outError) {
        Unload();
        outError.clear();

#if defined(_WIN32)
        HMODULE mod = LoadLibraryW(path.c_str());
        if (!mod) {
            outError = FormatWinError(GetLastError());
            return false;
        }
        m_Handle = static_cast<void*>(mod);
        return true;
#else
        void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle) {
            const char* err = dlerror();
            outError = err ? err : "dlopen failed";
            return false;
        }
        m_Handle = handle;
        return true;
#endif
    }

    void* DynamicLibrary::GetSymbol(const char* symbolName) const {
        if (!m_Handle || !symbolName) {
            return nullptr;
        }
#if defined(_WIN32)
        return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(m_Handle), symbolName));
#else
        return dlsym(m_Handle, symbolName);
#endif
    }

    void DynamicLibrary::Unload() {
        if (!m_Handle) {
            return;
        }
#if defined(_WIN32)
        FreeLibrary(static_cast<HMODULE>(m_Handle));
#else
        dlclose(m_Handle);
#endif
        m_Handle = nullptr;
    }

    bool OSProcess::LaunchDetached(
        const std::filesystem::path& exePath,
        const std::vector<std::string>& args,
        std::string& outError) {

        outError.clear();
#if defined(_WIN32)
        std::wstring cmdLine = QuoteArg(exePath.wstring());
        for (const auto& arg : args) {
            int wideLen = MultiByteToWideChar(CP_UTF8, 0, arg.c_str(), -1, nullptr, 0);
            if (wideLen > 0) {
                std::wstring wideArg(static_cast<size_t>(wideLen - 1), L'\0');
                MultiByteToWideChar(CP_UTF8, 0, arg.c_str(), -1, wideArg.data(), wideLen);
                cmdLine += L" " + QuoteArg(wideArg);
            }
        }

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(
                exePath.c_str(),
                cmdLine.data(),
                nullptr, nullptr, FALSE,
                DETACHED_PROCESS,
                nullptr, nullptr,
                &si, &pi)) {
            outError = FormatWinError(GetLastError());
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
#else
        const pid_t pid = fork();
        if (pid < 0) {
            outError = "fork() failed";
            return false;
        }
        if (pid == 0) {
            std::string exeStr = exePath.string();
            std::vector<char*> argv;
            argv.reserve(args.size() + 2);
            argv.push_back(exeStr.data());
            for (const auto& a : args) {
                argv.push_back(const_cast<char*>(a.c_str()));
            }
            argv.push_back(nullptr);
            execv(exeStr.c_str(), argv.data());
            _exit(127);
        }
        return true;
#endif
    }

    std::filesystem::path OSProcess::GetUserDocumentsDir() {
#if defined(_WIN32)
        PWSTR rawPath = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &rawPath)) && rawPath) {
            const std::filesystem::path docs(rawPath);
            CoTaskMemFree(rawPath);
            if (!docs.empty()) {
                return docs;
            }
        } else if (rawPath) {
            CoTaskMemFree(rawPath);
        }

        wchar_t profile[MAX_PATH]{};
        const DWORD len = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            std::filesystem::path fallback(profile);
            fallback /= L"Documents";
            return fallback;
        }
        return std::filesystem::current_path();
#else
        if (const char* xdgDocs = std::getenv("XDG_DOCUMENTS_DIR"); xdgDocs && *xdgDocs) {
            return std::filesystem::path(xdgDocs);
        }
        if (const char* home = std::getenv("HOME"); home && *home) {
            return std::filesystem::path(home) / "Documents";
        }
        return std::filesystem::current_path();
#endif
    }

}
