/*
 * Crash report for the PC build: on a fatal signal, writes the signal and a backtrace (function names; the build
 * is linked without PIE and with its symbols) to the terminal and to bt3_crash.txt in the current directory, then
 * lets the default action happen. So a crash someone else hits can be diagnosed from one file.
 */
#include <stdint.h>
#include "bt4_build_identity.h"
#include "zw_crash.h"

/* An atomic checkpoint only contains numeric IDs, never pointers into a model
 * that the exception handler would have to dereference. */
static uint32_t sWarriorCheckpoint;
static const char *const sWarriorPhase[] = {
    "none", "build warrior", "build preview", "repaint preview", "shade selection", "toggle T-pose", "save warrior",
    "open paint colour picker"
};

void Port_CrashWarrior(unsigned phase, int fighter, int detail) {
    if (phase >= sizeof(sWarriorPhase) / sizeof(sWarriorPhase[0])) return;
    __atomic_store_n(&sWarriorCheckpoint, (phase << 24) | (((unsigned)fighter & 0xfff) << 12) |
                     ((unsigned)detail & 0xfff), __ATOMIC_RELAXED);
}

#ifdef _WIN32
/* Windows: the exception code, the faulting address and the return addresses on the stack. The program is linked
   at a fixed address (0x20000000), so the numbers can be looked up in bt3.exe.map of the same build. */
#include <windows.h>
#include <io.h>
#include <wchar.h>
#include <stdint.h>
#include <stdio.h>
#include "bt4_build_identity.h"
extern const char *Port_DataSummary(void); /* plat_verify.c */

extern const char *volatile gPortStage; /* plat_mem.c: how far the start got */

/* The report is written with the system's own file calls and no C library (the crash may be inside it), from a
   VECTORED handler: those are called first, before the system checks the stack, so a crash on a stack the system
   does not like (the game runs on its own stack below 4 GB) is still reported. The handler only reports; what
   happens to the exception afterwards is unchanged. */
static HANDLE sCrashOut[2];
static wchar_t sReportPath[MAX_PATH + 32];
static wchar_t sFallbackReport[MAX_PATH + 32];

static void crash_put(const char *s) {
    DWORD n = 0, done, k;
    while (s[n] != '\0') {
        n++;
    }
    for (k = 0; k < 2; k++) {
        if (sCrashOut[k] != NULL && sCrashOut[k] != INVALID_HANDLE_VALUE) {
            WriteFile(sCrashOut[k], s, n, &done, NULL);
        }
    }
}

static void crash_hex(unsigned long long v) {
    char b[20];
    int i;
    b[0] = '0'; b[1] = 'x';
    for (i = 0; i < 16; i++) {
        b[2 + i] = "0123456789ABCDEF"[(v >> (60 - i * 4)) & 15];
    }
    b[18] = '\0';
    crash_put(b);
}

/* " (in <module file> + offset)" for an address */
static void crash_where(void *addr) {
    HMODULE m = NULL;
    char name[MAX_PATH];
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)addr, &m) && m != NULL &&
        GetModuleFileNameA(m, name, sizeof(name)) != 0) {
        crash_put(" (");
        crash_put(name);
        crash_put(" + ");
        crash_hex((unsigned long long)((char *)addr - (char *)m));
        crash_put(")");
    }
}

/* A handler backtrace loses the caller that faulted. Read the saved fault
 * stack separately, without dereferencing game pointers or allocating memory.
 * These are candidates, not an unwound call chain. */
static void crash_fault_stack(EXCEPTION_POINTERS *e){
#ifdef __x86_64__
    uintptr_t base=(uintptr_t)e->ContextRecord->Rsp;
    unsigned i;
    crash_put("\r\nfault-stack executable return candidates (not an unwound backtrace):\r\n");
    for(i=0;i<256;++i){
        uintptr_t value=0;SIZE_T got=0;MEMORY_BASIC_INFORMATION info;
        uintptr_t slot=base+i*sizeof(value);
        if(!ReadProcessMemory(GetCurrentProcess(),(LPCVOID)slot,&value,sizeof(value),&got)||got!=sizeof(value))break;
        if(!VirtualQuery((LPCVOID)value,&info,sizeof(info))||info.State!=MEM_COMMIT||
           !(info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))||
           (info.Protect&PAGE_GUARD))continue;
        crash_put("  stack ");crash_hex(slot);crash_put(" -> ");crash_hex(value);
        crash_where((void*)value);crash_put("\r\n");
    }
#endif
}

static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) {
    static LONG once;
    DWORD code = e->ExceptionRecord->ExceptionCode;
    NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
    void *frames[32];
    USHORT n, i;

    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_PRIV_INSTRUCTION && code != EXCEPTION_IN_PAGE_ERROR) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    if (InterlockedExchange(&once, 1) != 0) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    sCrashOut[0] = GetStdHandle(STD_ERROR_HANDLE);
    sCrashOut[1] = CreateFileW(sReportPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (sCrashOut[1] == INVALID_HANDLE_VALUE && sFallbackReport[0])
        sCrashOut[1] = CreateFileW(sFallbackReport, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    crash_put("bt3: crashed: exception ");
    crash_hex(code);
    crash_put(" at ");
    crash_hex((unsigned long long)(uintptr_t)e->ExceptionRecord->ExceptionAddress);
    crash_where(e->ExceptionRecord->ExceptionAddress);
    crash_put("\r\nbuild: " BT4_BUILD_IDENTITY "\r\nthread: ");crash_hex(GetCurrentThreadId());
    if (code == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2) {
        crash_put(e->ExceptionRecord->ExceptionInformation[0] == 1 ? "\r\nwriting address " : e->ExceptionRecord->ExceptionInformation[0] == 8 ? "\r\nexecuting address " : "\r\nreading address ");
        crash_hex(e->ExceptionRecord->ExceptionInformation[1]);
    }
    crash_put("\r\nlast step reached: ");
    crash_put(gPortStage ? gPortStage : "(startup)");
    const uint32_t zw = __atomic_load_n(&sWarriorCheckpoint, __ATOMIC_RELAXED);
    if (zw >> 24) {
        crash_put("\r\nlast Z Warriors checkpoint: "); crash_put(sWarriorPhase[zw >> 24]);
        crash_put(" fighter="); crash_hex((zw >> 12) & 0xfff);
        crash_put(" detail="); crash_hex(zw & 0xfff);
    }
#ifdef __x86_64__
    crash_put("\r\nrsp "); crash_hex(e->ContextRecord->Rsp);
    crash_put(" rbp "); crash_hex(e->ContextRecord->Rbp);
    crash_put("\r\nrax "); crash_hex(e->ContextRecord->Rax);
    crash_put(" rbx "); crash_hex(e->ContextRecord->Rbx);
    crash_put(" rcx "); crash_hex(e->ContextRecord->Rcx);
    crash_put(" rdx "); crash_hex(e->ContextRecord->Rdx);
    crash_put("\r\nrsi "); crash_hex(e->ContextRecord->Rsi);
    crash_put(" rdi "); crash_hex(e->ContextRecord->Rdi);
    crash_put(" r8 "); crash_hex(e->ContextRecord->R8);
    crash_put(" r9 "); crash_hex(e->ContextRecord->R9);
#endif
    crash_put("\r\nthread stack as the system knows it: ");
    crash_hex((unsigned long long)(uintptr_t)tib->StackLimit);
    crash_put(" to ");
    crash_hex((unsigned long long)(uintptr_t)tib->StackBase);
    if (Port_DataSummary()[0] != '\0') { /* (plat_verify.c: not the original disc's data) */
        crash_put("\r\n");
        crash_put(Port_DataSummary());
    }
    crash_fault_stack(e);
    crash_put("\r\nexception-handler backtrace (not the original fault stack):\r\n");
    n = RtlCaptureStackBackTrace(0, 32, frames, NULL);
    for (i = 0; i < n; i++) {
        crash_hex((unsigned long long)(uintptr_t)frames[i]);
        crash_where(frames[i]);
        crash_put("\r\n");
    }
    crash_put("bt3: the same report is in bt3_crash.txt\r\n");
    if (sCrashOut[1] != INVALID_HANDLE_VALUE) {
        CloseHandle(sCrashOut[1]);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* (priority 101: before the other start-up code of the port, which reads the game data and reserves memory) */
__attribute__((constructor(101))) static void crash_init(void) {
    DWORD length = GetModuleFileNameW(NULL, sReportPath, MAX_PATH);
    if (length >= MAX_PATH) length = 0;
    while (length && sReportPath[length - 1] != L'\\' && sReportPath[length - 1] != L'/') length--;
    wcscpy(sReportPath + length, L"bt3_crash.txt");
    length = GetTempPathW(MAX_PATH, sFallbackReport);
    if (length && length < MAX_PATH) wcscpy(sFallbackReport + length, L"bt3_crash.txt");
    else sFallbackReport[0] = L'\0';
    /* The program is a window program (no console window of its own). Started from a terminal, its messages go
       to that terminal; started by the setup with a pipe, the pipe is kept. */
    if (GetStdHandle(STD_OUTPUT_HANDLE) == NULL && AttachConsole(ATTACH_PARENT_PROCESS)) {
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
    } else if (GetStdHandle(STD_ERROR_HANDLE) == NULL) {
        /* Started from the Explorer or a shortcut: no terminal and no pipe, and what the program says would be lost.
           It goes to bt3_log.txt next to the program instead (the run before kept as bt3_log_prev.txt), so that a
           report can carry it. Nothing when that folder cannot be written. */
        wchar_t path[MAX_PATH + 32], prev[MAX_PATH + 32];
        DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
        while (n > 0 && path[n - 1] != L'\\' && path[n - 1] != L'/') {
            n--;
        }
        if (n > 0) {
            wcscpy(path + n, L"bt3_log.txt");
            wcscpy(prev, path);
            wcscpy(prev + n, L"bt3_log_prev.txt");
            MoveFileExW(path, prev, MOVEFILE_REPLACE_EXISTING);
            if (_wfreopen(path, L"w", stderr) != NULL) {
                _dup2(_fileno(stderr), _fileno(stdout));
            }
        }
    }
    /* nothing held back in a buffer: what was printed before a crash is in the log */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    AddVectoredExceptionHandler(1, on_crash);
}
#elif defined(__ANDROID__)
/* Android: no handlers of our own. The Java runtime of the app's process uses SIGSEGV itself (null checks, stack
   overflow), and the system's crash reporter (debuggerd) already writes the backtrace, with function names, to the
   log (adb logcat) and to a tombstone. (as Dragon Rage's plat_crash.c) */
#else
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

extern const char *Port_DataSummary(void); /* plat_verify.c */

static void put(int fd, const char *s) {
    if (write(fd, s, strlen(s)) < 0) {
    }
}

#if defined(__APPLE__)
/* macOS: the address that was reached, and the same as a game address (port_addr.h): a game address used without
   its conversion shows here as an address below 4 GB, which macOS never maps. */
#include "port_addr.h"
#include <sys/ucontext.h>
static void *sFault;
static ucontext_t *sCtx;
static void put_hex(int fd, unsigned long long v) {
    char b[19];
    int i;
    b[0] = '0';
    b[1] = 'x';
    for (i = 0; i < 16; i++) {
        b[2 + i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 15];
    }
    b[18] = '\0';
    put(fd, b);
}
#endif

static void on_crash(int sig) {
    void *frames[48];
    int n = backtrace(frames, 48), fd = open("bt3_crash.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644), k;
    const char *name = sig == SIGSEGV ? "SIGSEGV (bad memory access)" : sig == SIGFPE ? "SIGFPE (arithmetic)" :
                       sig == SIGILL ? "SIGILL (bad instruction)" : sig == SIGBUS ? "SIGBUS" : "SIGABRT";

    const uint32_t zw = __atomic_load_n(&sWarriorCheckpoint, __ATOMIC_RELAXED);
    for (k = 0; k < 2; k++) {
        int out = k == 0 ? 2 : fd;
        if (out < 0) {
            continue;
        }
        put(out, "bt3: crashed: ");
        put(out, name);
        put(out, "\nbuild: " BT4_BUILD_IDENTITY);
        if (zw >> 24) {
            char details[] = " fighter=000 detail=000";
            for (unsigned i = 0; i < 3; i++) {
                const char *hex = "0123456789abcdef";
                details[9 + i] = hex[(zw >> (20 - 4 * i)) & 15];
                details[20 + i] = hex[(zw >> (8 - 4 * i)) & 15];
            }
            put(out, "\nlast Z Warriors checkpoint: ");
            put(out, sWarriorPhase[zw >> 24]);
            put(out, details);
        }
        if (Port_DataSummary()[0] != '\0') { /* (plat_verify.c: not the original disc's data) */
            put(out, "\n");
            put(out, Port_DataSummary());
        }
#ifdef __APPLE__
        put(out, "\naddress ");
        put_hex(out, (unsigned long long)(uintptr_t)sFault);
        put(out, " (game address ");
        put_hex(out, (unsigned long long)(uint32_t)((uintptr_t)sFault - PORT_WINDOW));
        put(out, ")");
        if (sCtx != NULL) { /* the registers when it happened: pc is the instruction (the backtrace starts above it) */
            int r;
            put(out, "\npc ");
            put_hex(out, sCtx->uc_mcontext->__ss.__pc);
            put(out, " lr ");
            put_hex(out, sCtx->uc_mcontext->__ss.__lr);
            put(out, " sp ");
            put_hex(out, sCtx->uc_mcontext->__ss.__sp);
            for (r = 0; r < 29; r++) {
                put(out, r % 4 == 0 ? "\n" : " ");
                put(out, "x");
                put(out, (const char[]){(char)('0' + r / 10), (char)('0' + r % 10), 0});
                put(out, " ");
                put_hex(out, sCtx->uc_mcontext->__ss.__x[r]);
            }
        }
#endif
        put(out, "\nbacktrace (innermost first):\n");
        backtrace_symbols_fd(frames, n, out);
    }
    if (fd >= 0) {
        close(fd);
        put(2, "bt3: the same report is in bt3_crash.txt\n");
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

#ifdef __APPLE__
static void on_crash_info(int sig, siginfo_t *si, void *ctx) {
    sCtx = (ucontext_t *)ctx;
    sFault = si->si_addr;
    on_crash(sig);
}
#endif

__attribute__((constructor)) static void crash_init(void) {
    static const int sigs[] = {SIGSEGV, SIGFPE, SIGILL, SIGBUS, SIGABRT};
    unsigned i;

    for (i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) {
#ifdef __APPLE__
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = on_crash_info;
        sa.sa_flags = SA_SIGINFO;
        sigaction(sigs[i], &sa, NULL);
#else
        signal(sigs[i], on_crash);
#endif
    }
}
#endif
