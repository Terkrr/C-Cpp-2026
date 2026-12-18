#ifndef CPP_PROC_H
#define CPP_PROC_H
// 2026-12-16: 纯 C++/Win32 子进程运行工具(供 C++ 工具链: equiv_audit / time_cmp 等使用)
// 功能: 传 stdin 数据、合并收 stdout+stderr(避免管道死锁)、注入/覆盖环境变量、带超时、返回耗时
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <chrono>

namespace wproc {

struct Result {
    int exitCode;      // 正常退出码; 超时被 kill 时为 -999; 启动失败 -1
    std::string out;   // stdout+stderr 合并文本
    double ms;
};

inline std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), 0, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

inline std::wstring quoteArg(const std::wstring& a) {
    if (a.find(L' ') == std::wstring::npos && a.find(L'\t') == std::wstring::npos) return a;
    std::wstring r = L"\"";
    for (wchar_t c : a) {
        if (c == L'"') r += L"\\\"";
        else r += c;
    }
    r += L"\"";
    return r;
}

inline bool ieqPrefix(const std::wstring& line, const std::wstring& keyeq) {
    if (line.size() < keyeq.size()) return false;
    for (size_t i = 0; i < keyeq.size(); i++) {
        wchar_t a = line[i], b = keyeq[i];
        if (a >= L'a' && a <= L'z') a -= 32;
        if (b >= L'a' && b <= L'z') b -= 32;
        if (a != b) return false;
    }
    return true;
}

// 构造 CreateProcess 用的环境块: 继承当前进程环境 + extra 覆盖(同名键替换)
inline std::vector<wchar_t> buildEnvBlock(const std::vector<std::pair<std::string, std::string>>& extra) {
    std::vector<std::wstring> items;
    LPWCH env = GetEnvironmentStringsW();
    if (env) {
        for (LPWCH p = env; *p;) {
            std::wstring s(p);
            p += s.size() + 1;
            items.push_back(s);
        }
        FreeEnvironmentStringsW(env);
    }
    for (const auto& kv : extra) {
        std::wstring key = widen(kv.first);
        std::wstring pref = key + L"=";
        std::wstring val = kv.second.empty() ? L"" : widen(kv.second);
        bool found = false;
        for (auto& it : items) {
            if (ieqPrefix(it, pref)) { it = key + L"=" + val; found = true; break; }
        }
        if (!found) items.push_back(key + L"=" + val);
    }
    auto lower = [](std::wstring s) {
        for (auto& c : s) if (c >= L'A' && c <= L'Z') c += 32;
        return s;
    };
    std::sort(items.begin(), items.end(), [&](const std::wstring& a, const std::wstring& b) {
        return lower(a) < lower(b);
    });
    std::wstring block;
    for (const auto& s : items) { block += s; block.push_back(L'\0'); }
    block.push_back(L'\0');
    return std::vector<wchar_t>(block.begin(), block.end());
}

// 运行子进程; stdinData 写完即关; stdout+stderr 合并读; 超时 kill
inline Result run(const std::string& exe, const std::string& args,
                  const std::string& stdinData,
                  const std::vector<std::pair<std::string, std::string>>& extra = {},
                  int timeoutMs = 300000) {
    Result res; res.exitCode = -1; res.ms = 0;
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa); sa.lpSecurityDescriptor = 0; sa.bInheritHandle = TRUE;
    HANDLE inR = 0, inW = 0, outR = 0, outW = 0;
    if (!CreatePipe(&inR, &inW, &sa, 0)) return res;
    if (!CreatePipe(&outR, &outW, &sa, 0)) {
        CloseHandle(inR); CloseHandle(inW); return res;
    }
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = inR;
    si.hStdOutput = outW;
    si.hStdError = outW; // 合并到同一管道, 单线程读不会死锁
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    std::wstring cmd = quoteArg(widen(exe));
    if (!args.empty()) cmd += L" " + widen(args);
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);
    std::vector<wchar_t> envBuf = buildEnvBlock(extra);

    auto t0 = std::chrono::steady_clock::now();
    BOOL ok = CreateProcessW(0, cmdBuf.data(), 0, 0, TRUE,
                             CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                             envBuf.data(), 0, &si, &pi);
    CloseHandle(inR); CloseHandle(outW);
    if (!ok) {
        CloseHandle(inW); CloseHandle(outR);
        return res;
    }
    // 写 stdin
    if (!stdinData.empty()) {
        size_t off = 0;
        while (off < stdinData.size()) {
            DWORD w = 0;
            DWORD chunk = (DWORD)std::min<size_t>(stdinData.size() - off, 32768);
            if (!WriteFile(inW, stdinData.data() + off, chunk, &w, 0) || w == 0) break;
            off += w;
        }
    }
    CloseHandle(inW);
    // 读 stdout+stderr 到 EOF
    {
        char buf[8192];
        for (;;) {
            DWORD n = 0;
            if (!ReadFile(outR, buf, sizeof(buf), &n, 0) || n == 0) break;
            res.out.append(buf, n);
        }
    }
    CloseHandle(outR);
    DWORD wr = WaitForSingleObject(pi.hProcess, (DWORD)timeoutMs);
    if (wr == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 0);
        WaitForSingleObject(pi.hProcess, 2000);
        res.exitCode = -999;
    } else {
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        res.exitCode = (int)code;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    auto t1 = std::chrono::steady_clock::now();
    res.ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return res;
}

} // namespace wproc

#endif
