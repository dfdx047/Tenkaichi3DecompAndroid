/*
 * Memory of the PC build.
 *
 * The game was written for a machine with 32 MB at fixed addresses and it stores pointers in 32-bit fields, so the
 * 32-bit PC build gives it memory at PS2 addresses:
 *   0x003BE730..0x02000000  the game heap. The game takes it with ONE malloc at start-up (Heap_Create,
 *                           0x1EFB000 minus the end of the menu overlay); Port_Malloc returns the address the
 *                           PS2's malloc returns (0x3BE730, read from a save state), so heap pointers have the
 *                           same values as on the console and memory can be compared with an emulator dump.
 *   0x10000000, 0x12000000  hardware registers (timers, DMA, GS): plain memory here, so reads give what was last
 *                           written (0 at start: "transfer finished").
 *   0x70000000              the 16 KB scratchpad.
 */
#include "port_host.h"
/* The 64-bit builds (x86-64 PC, arm64 Android): the game's pointers stay 4 bytes (port/tools/ptr32.py), so all of
   its memory, the program included, has to lie below 4 GB. */
#if defined(__x86_64__) || defined(__aarch64__)
#define PORT_LP64 1
#else
#define PORT_LP64 0
#endif
#include "port_addr.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int gPortVariant = 1; /* Dedicated BT4 build. */

#define HEAP_BASE 0x003BE000u  /* page that holds the first address */
#define HEAP_FIRST 0x003BE730u /* what the PS2's malloc returns for the game heap (gHeapStart in a PCSX2 save state) */
#define HEAP_END 0x02000000u

static uint32_t sHeapNext = HEAP_FIRST, sHeapEnd = HEAP_END;

/* The 64-bit builds (the game's pointers 4 bytes wide, ptr32.py) keep the port's blocks for the game in a region of
   their own (Port_LowAlloc); the 32-bit build uses the C library's. */
#if defined(__x86_64__) || defined(__aarch64__) || defined(__APPLE__)
#define PORT_LOW_REGION 1
#else
#define PORT_LOW_REGION 0
#endif

/* How far the start got, for the crash report (plat_crash.c). */
const char *volatile gPortStage = "starting";

/* Where the game's own part of its stack ends (the stack the game's main() runs on). Saving and restoring the
   game's state covers the stack up to here. On Linux the thread library's own data for the thread lies above it
   (its control block and thread-local variables, the C library's per-thread memory cache among them), which a
   restore must leave alone. */
static uint8_t *sGameStackTop;

#ifdef _WIN32
#include <direct.h> /* chdir */
/* ------------------------------------------------------------------------------------------------------ Windows
   The same needs, with Windows' means (the 64-bit build only; its pointers are 4 bytes wide, see ptr32.py):
     - the program is linked at 0x20000000 and not relocated (port/tools/link.py);
     - the hardware-register areas and the scratchpad are reserved at their PS2 addresses, which a 64-bit Windows
       process leaves free;
     - the game heap: at its PS2 address if that is free, else anywhere below 2 GB. A Windows process has its first
       stack and heap in that low area, so the PS2 address is often taken; nothing in the game depends on it (only
       comparing memory with a console dump does), and Port_Malloc just starts from wherever the region is;
     - the game's stack: if the process's own stack is above 4 GB, main() runs on a stack reserved low. */
#include <windows.h>

/* Reserves `size` bytes somewhere between 0x30000000 and 2 GB (clear of the program at 0x20000000). */
static void *low_alloc(size_t size) {
    uintptr_t addr = 0x30000000u;
    MEMORY_BASIC_INFORMATION mbi;

    size = (size + 0xFFFF) & ~(size_t)0xFFFF;
    while (addr < 0x7F000000u && VirtualQuery((void *)addr, &mbi, sizeof(mbi)) != 0) {
        uintptr_t base = ((uintptr_t)mbi.BaseAddress + 0xFFFF) & ~(uintptr_t)0xFFFF;
        uintptr_t end = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (mbi.State == MEM_FREE && base + size <= end && base + size <= 0x7F000000u) {
            void *p = VirtualAlloc((void *)base, size, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE); /* (the heap may land here) */
            if (p != NULL) {
                return p;
            }
        }
        addr = end > addr ? end : addr + 0x10000;
    }
    return NULL;
}

static void map(uint32_t addr, uint32_t size, const char *what) {
    uint32_t base = addr & ~0xFFFFu; /* reservations start on 64 KB boundaries */

    if (VirtualAlloc((void *)(uintptr_t)base, size + (addr - base), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != (void *)(uintptr_t)base) {
        fprintf(stderr, "bt3: cannot reserve %s at 0x%08X (error %lu)\n", what, addr, (unsigned long)GetLastError());
        exit(2);
    }
}

static void map_heap(void) {
    uint32_t base = HEAP_BASE & ~0xFFFFu;
    /* (write tracking: gs/state.c asks which of the heap's pages were written; costs nothing until it does) */
    uint8_t *p = VirtualAlloc((void *)(uintptr_t)base, HEAP_END - base, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);

    if (p != NULL) {
        return; /* at the PS2's address */
    }
    p = low_alloc(HEAP_END - HEAP_BASE);
    if (p == NULL) {
        fprintf(stderr, "bt3: no room for the game heap (%u MB) below 2 GB\n", (HEAP_END - HEAP_BASE) >> 20);
        exit(2);
    }
    sHeapNext = (uint32_t)(uintptr_t)p + (HEAP_FIRST - HEAP_BASE);
    sHeapEnd = (uint32_t)(uintptr_t)p + (HEAP_END - HEAP_BASE);
}

/* The same search, reserving the address range only (the region of Port_LowAlloc commits its pages as it grows). */
static void *low_reserve(size_t size) {
    uintptr_t addr = 0x30000000u;
    MEMORY_BASIC_INFORMATION mbi;

    size = (size + 0xFFFF) & ~(size_t)0xFFFF;
    while (addr < 0x7F000000u && VirtualQuery((void *)addr, &mbi, sizeof(mbi)) != 0) {
        uintptr_t base = ((uintptr_t)mbi.BaseAddress + 0xFFFF) & ~(uintptr_t)0xFFFF;
        uintptr_t end = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        if (mbi.State == MEM_FREE && base + size <= end && base + size <= 0x7F000000u) {
            void *p = VirtualAlloc((void *)base, size, MEM_RESERVE | MEM_WRITE_WATCH, PAGE_READWRITE);
            if (p != NULL) {
                return p;
            }
        }
        addr = end > addr ? end : addr + 0x10000;
    }
    return NULL;
}

extern int __real_main(int argc, char **argv);
extern void Port_CallOnStack(void (*fn)(void), void *top);
PORT_HOST static int sArgc = 0, sResult = 0; /* (the process's own arguments: an address on its stack, not game state) */
PORT_HOST static char **sArgv = NULL;

/* fn() with the stack pointer at `top` (Windows x64 calling convention: fn in rcx, top in rdx). */
__asm__(".text\n.globl Port_CallOnStack\nPort_CallOnStack:\n"
        "    pushq %rbp\n    movq %rsp, %rbp\n    movq %rdx, %rsp\n    subq $32, %rsp\n    callq *%rcx\n"
        "    movq %rbp, %rsp\n    popq %rbp\n    retq\n");

static void game_main(void) {
    sResult = __real_main(sArgc, sArgv);
}

int __wrap_main(int argc, char **argv) {
    enum { STACK_SIZE = 0x01000000 };
    NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
    void **dealloc = (void **)((uint8_t *)tib + 0x1478); /* TEB.DeallocationStack */
    void *base = tib->StackBase, *limit = tib->StackLimit, *old = *dealloc;
    uint8_t *stack;
    sArgc = argc;
    sArgv = argv;
    if (getenv("BT3_SIGN_TEST") != NULL) { /* testing the build key's signature (gs/net_match.c): prints and ends */
        extern int Match_SignTest(void);
        return Match_SignTest();
    }
    if (getenv("BT3_CRASH_TEST") != NULL) { /* testing the crash report */
        *(volatile int *)(uintptr_t)8 = 0;
    }
    if (getenv("BT3_STACK_TEST") != NULL) { /* testing the move to a low stack where the process's own is low already */
        tib = (NT_TIB *)NtCurrentTeb();
    } else
    if ((uintptr_t)&stack < 0xFFF00000u) {
        sGameStackTop = (uint8_t *)__builtin_frame_address(0);
        gPortStage = "the game is running (on the process's own stack)";
        return __real_main(argc, argv); /* the process's own stack is low already */
    }
    gPortStage = "moving to a stack below 4 GB";
    stack = low_alloc(STACK_SIZE);
    if (stack == NULL) {
        fprintf(stderr, "bt3: no room for the game's stack below 2 GB\n");
        return 2;
    }
    tib->StackBase = stack + STACK_SIZE; /* the system checks these on exceptions and when the stack grows */
    tib->StackLimit = stack;
    *dealloc = stack;
    sGameStackTop = stack + STACK_SIZE;
    gPortStage = "the game is running (on a stack of its own below 4 GB)";
    Port_CallOnStack(game_main, stack + STACK_SIZE);
    tib->StackBase = base;
    tib->StackLimit = limit;
    *dealloc = old;
    return sResult;
}

#elif defined(__APPLE__)
/* -------------------------------------------------------------------------------------------------------- macOS
   The same regions, in the window of the game's addresses (port_addr.h): each at W + its PS2 address. The program
   itself starts 0x20000000 into the window (port/tools/link.py), its globals are game addresses like the rest.
     - pages are 16 KB on Apple Silicon: a region starts on the page that holds its first address;
     - mmap is given the address as a hint (no MAP_FIXED, which would replace whatever is there): macOS takes the
       hint when the range is free, and anything else is reported;
     - the game's main() runs on a stack in the window (the game stores addresses of its locals), on the main
       thread.
   The entry point of the program is __wrap_main (link.py: ld64 has no --wrap; the game's main() is called by
   name). */
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/mman.h>
#include <unistd.h>

/* The window's base for the game's code (port/tools/macwin/macwin.cpp loads it in every function). */
void *Port_Window = (char *)&_mh_execute_header - 0x20000000u;

/* The window starts on a 4 GB boundary (link.py places the program at 1 TB + 0x20000000), so that the low 32 bits of
   any address in it ARE the game address, as on Linux, where the two are equal: the game passes addresses as
   integers and integers as addresses through its function pointers (a task's argument is a `void *` to some and a
   character number to others), and those keep their 4 bytes. The system moves programs by a random amount at
   start (ASLR); when it has, the program starts itself again in the same process with that switched off, as a
   debugger does. */
#define _POSIX_SPAWN_DISABLE_ASLR 0x0100
static void window_aligned(void) {
    char path[4096];
    uint32_t size = sizeof(path);
    posix_spawnattr_t attr;

    if ((PORT_WINDOW & 0xFFFFFFFFu) == 0) {
        unsetenv("BT3_NO_ASLR");
        return;
    }
    if (getenv("BT3_NO_ASLR") == NULL && _NSGetExecutablePath(path, &size) == 0 && posix_spawnattr_init(&attr) == 0) {
        setenv("BT3_NO_ASLR", "1", 1);
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETEXEC | _POSIX_SPAWN_DISABLE_ASLR);
        posix_spawn(NULL, path, NULL, &attr, *_NSGetArgv(), *_NSGetEnviron()); /* (returns only on failure) */
    }
    fprintf(stderr, "bt3: the program was not loaded at the address it needs (window at %p) and could not be started again there\n",
            (void *)PORT_WINDOW);
    exit(4);
}

static void *map_at(uint32_t addr, uint32_t size) {
    uintptr_t page = (uintptr_t)getpagesize(), at = (PORT_WINDOW + addr) & ~(page - 1);
    size_t n = (size_t)((PORT_WINDOW + addr + size - at + page - 1) & ~(page - 1));
    void *p = mmap((void *)at, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);

    if (p != (void *)at) {
        if (p != MAP_FAILED) {
            munmap(p, n);
        }
        return NULL;
    }
    return p;
}

static void map(uint32_t addr, uint32_t size, const char *what) {
    if (map_at(addr, size) == NULL) {
        fprintf(stderr, "bt3: cannot map %s at window + 0x%08X\n", what, addr);
        exit(2);
    }
}

static void map_heap(void) {
    map(HEAP_BASE, HEAP_END - HEAP_BASE, "the game heap");
}

#define STACK_BASE 0x02000000u
#define STACK_SIZE 0x01000000u
extern int main(int argc, char **argv);
extern void Port_CallOnStack(void (*fn)(void), void *top);
PORT_HOST static int sArgc = 0, sResult = 0; /* (the process's own arguments: an address on its stack, not game state) */
PORT_HOST static char **sArgv = NULL;

/* fn() with the stack pointer at `top`. The game runs on the main thread (Cocoa, and so SDL's windows and events,
   work there only), on a stack in the window. */
__asm__(".text\n.globl _Port_CallOnStack\n.p2align 2\n_Port_CallOnStack:\n"
        "    stp x29, x30, [sp, #-16]!\n    mov x29, sp\n    mov sp, x1\n    blr x0\n"
        "    mov sp, x29\n    ldp x29, x30, [sp], #16\n    ret\n");

static void game_main(void) {
    sResult = main(sArgc, sArgv);
}

int __wrap_main(int argc, char **argv) {
    sArgc = argc;
    sArgv = argv;
    sGameStackTop = (uint8_t *)Port_Ptr(STACK_BASE + STACK_SIZE);
    gPortStage = "the game is running (on its stack in the window)";
    Port_CallOnStack(game_main, sGameStackTop);
    return sResult;
}

#else
/* -------------------------------------------------------------------------------------------------------- Linux */
#include <sys/mman.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif
/* Android: ranges the loader claimed for the engine as soon as it was loaded (BT3_LOW_RESERVED, "lo-hi;lo-hi" in
   hex). The engine maps over its own reservation there (MAP_FIXED); anywhere else it must not replace a mapping. */
static int fixed_flag(uintptr_t lo, size_t len) {
    const char *p = getenv("BT3_LOW_RESERVED");
    while (p != NULL && *p != '\0') {
        unsigned long a = 0, b = 0;
        if (sscanf(p, "%lx-%lx", &a, &b) == 2 && lo >= a && lo + len <= b) {
            return MAP_FIXED;
        }
        p = strchr(p, ';');
        p = p != NULL ? p + 1 : NULL;
    }
    return MAP_FIXED_NOREPLACE;
}

static void map(uint32_t addr, uint32_t size, const char *what) {
    /* whole pages around the region (the system's pages may be 16 KB: an Android device's) */
    uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), base = addr & ~(page - 1), len = (addr - base + size + page - 1) & ~(page - 1);
    void *p = mmap((void *)(uintptr_t)base, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | fixed_flag(base, len),
                   -1, 0);

    if (p != (void *)(uintptr_t)base) {
        fprintf(stderr, "bt3: cannot map %s at 0x%08X\n", what, addr);
#ifdef __ANDROID__
        /* (straight to the system log too: the process ends before the app's log thread reads stderr) */
        __android_log_print(6 /* ANDROID_LOG_ERROR */, "bt3", "cannot map %s at 0x%08X", what, addr);
#endif
        exit(2);
    }
}

static void map_heap(void) {
#ifdef __ANDROID__
    /* At its PS2 address if that is free; else, as on Windows, anywhere between 0x30000000 and the scratchpad (0x70000000) (nothing in the
       game depends on the address: Port_Malloc starts wherever the region is). Some phones have something of their
       own there (a Redmi with HyperOS 2: "cannot map the game heap at 0x003BE000", the game closed at once). */
    uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), len = (HEAP_END - HEAP_BASE + page - 1) & ~(page - 1);
    uintptr_t at;
    void *p = mmap((void *)(uintptr_t)HEAP_BASE, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | fixed_flag(HEAP_BASE, len), -1, 0);
    if (p == (void *)(uintptr_t)HEAP_BASE) {
        return;
    }
    if (p != MAP_FAILED) {
        munmap(p, len);
    }
    for (at = 0x30000000u; at + len <= 0x70000000u; at += 0x01000000u) { /* (below the scratchpad at 0x70000000) */
        p = mmap((void *)at, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (p == (void *)at) {
            sHeapNext = (uint32_t)at + (HEAP_FIRST - HEAP_BASE);
            sHeapEnd = (uint32_t)at + (HEAP_END - HEAP_BASE);
            fprintf(stderr, "bt3: the game heap's PS2 address is taken in this process: the heap is at 0x%08X instead\n", (unsigned)at);
            __android_log_print(5 /* ANDROID_LOG_WARN */, "bt3", "the game heap is at 0x%08X (its PS2 address is taken)", (unsigned)at);
            return;
        }
        if (p != MAP_FAILED) {
            munmap(p, len);
        }
    }
#endif
    map(HEAP_BASE, HEAP_END - HEAP_BASE, "the game heap");
}

#if PORT_LP64
/* The 64-bit build: the game's pointers are still 4 bytes wide (port/tools/ptr32.py), so everything the game can
   point at has to lie below 4 GB.
     - the program itself: linked at 0x20000000 (port/tools/link.py), clear of the regions above;
     - the C library's heap: kept in the break area that follows the program (no mmap, one arena), because
       handles the port gives to the game (files, sound players) come from it;
     - the stack of the thread that runs the game: the game stores addresses of local variables, so its main()
       runs on a thread whose stack is mapped right above the heap (the process's own stack is far above 4 GB).
       Below the program at 0x20000000 on purpose: the C library's own heap starts at a random place in the
       gigabyte ABOVE the program, and a fixed address there (this stack used to be at 0x60000000) is sometimes
       taken, which stopped the program at start now and then. */
#include <malloc.h>
#include <pthread.h>
#define STACK_BASE 0x02000000u
#define STACK_SIZE 0x01000000u
#ifdef __ANDROID__
/* Android: where an app's Java heap sits below 4 GB differs from device to device (0x02000000 on some), so the
   stack goes at STACK_BASE when that is free, else in the first free place below 4 GB (plat_mem's map_anywhere). */
static uint32_t sStackBase = STACK_BASE;
#define STACK_AT sStackBase
uint8_t gPortHwRegs[0x10000] __attribute__((aligned(65536))); /* the PS2's registers at 0x10000000 (irfix.py) */
uint8_t gPortGsRegs[0x2000] __attribute__((aligned(65536)));  /* and at 0x12000000 */
#else
#define STACK_AT STACK_BASE
#endif
extern int __real_main(int argc, char **argv);
PORT_HOST static int sArgc = 0, sResult = 0; /* (the process's own arguments: an address on its stack, not game state) */
PORT_HOST static char **sArgv = NULL;

/* Where the game's own part of the thread's stack ends: above this frame lie the thread library's own data for
   the thread (its control block and thread-local variables are at the top of the stack it was given, among them
   the C library's per-thread memory cache). Saving and restoring the game's state must leave those alone. */
static void *game_thread(void *arg) {
    (void)arg;
    sGameStackTop = (uint8_t *)__builtin_frame_address(0);
    sResult = __real_main(sArgc, sArgv);
    return NULL;
}

int __wrap_main(int argc, char **argv) {
    pthread_attr_t attr;
    pthread_t th;

    sArgc = argc;
    sArgv = argv;
    if (getenv("BT3_SIGN_TEST") != NULL) { /* testing the build key's signature (gs/net_match.c): prints and ends */
        extern int Match_SignTest(void);
        return Match_SignTest();
    }
    pthread_attr_init(&attr);
    pthread_attr_setstack(&attr, (void *)(uintptr_t)STACK_AT, STACK_SIZE);
    if (pthread_create(&th, &attr, game_thread, NULL) != 0) {
        fprintf(stderr, "bt3: cannot start the game thread\n");
        return 2;
    }
    pthread_join(th, NULL);
    return sResult;
}
#endif
#endif

/* ---- The game's own data, fetched from the user's disc (release builds).
   A program made by port/tools/strip_data.py has the data tables of the game's two programs and the VU1
   microprograms set to zero, and a list next to it (<program>.dat) of where each run of bytes comes from: the
   user's SLUS_219.78 (as a flat image from 0x100000) or BIN/DBZP.BIN. This copies them in before anything else
   runs. A program without that list still has the data linked in (the developer's build) and nothing happens. */
#define ROM_BASE 0x100000u
#define ROM_END 0x2FF180u

/* Set to 1 in the file by strip_data.py: this program does not work without its list. (2, not 0: it has to be in
   the file, not in the zero-filled part of memory.) */
volatile uint32_t gPortDataStripped = 2;

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *fp = fopen(path, "rb");
    uint8_t *buf;
    long n;

    if (fp == NULL) {
        return NULL;
    }
    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    buf = malloc((size_t)n + 1);
    if (buf == NULL || fread(buf, 1, (size_t)n, fp) != (size_t)n) {
        fclose(fp);
        free(buf);
        return NULL;
    }
    fclose(fp);
    *size = (size_t)n;
    return buf;
}

static void data_fail(const char *what, const char *path) {
    fprintf(stderr, "bt3: %s%s%s\n     The game's data comes from your own disc image; run the setup (BT4decomp-setup) to unpack it.\n", what,
            path != NULL ? ": " : "", path != NULL ? path : "");
    exit(2);
}

static void Port_LoadGameData(void) {
    char exe[1024], path[1200];
    const char *root = getenv("BT3_DATA") != NULL ? getenv("BT3_DATA") : "gamedata";
    uint8_t *list, *elf, *src[2] = {NULL, NULL};
    size_t listSize = 0, elfSize = 0, srcSize[2] = {0, 0};
    uint64_t hash = 0xCBF29CE484222325ull, want;
    uint32_t count, i, k;
    /* Android: the engine may have been loaded elsewhere than it was linked (android/.../loader.c), and the list has
       the linked addresses */
    long bias = getenv("BT3_ENGINE_BIAS") != NULL ? atol(getenv("BT3_ENGINE_BIAS")) : 0;
#ifdef _WIN32
    long n = (long)GetModuleFileNameA(NULL, exe, sizeof(exe) - 1);
#elif defined(__APPLE__)
    uint32_t exeSize = sizeof(exe) - 1;
    long n = _NSGetExecutablePath(exe, &exeSize) == 0 ? (long)strlen(exe) : -1;
#else
    long n = getenv("BT3_EXE") != NULL ? (long)snprintf(exe, sizeof(exe), "%s", getenv("BT3_EXE"))
                                        : (long)readlink("/proc/self/exe", exe, sizeof(exe) - 1);
#endif

    if (n <= 0 || n >= (long)sizeof(exe) - 1) {
        return;
    }
    exe[n] = '\0';
    if (gPortDataStripped == 1 && getenv("BT3_DATA") == NULL) {
        /* A release program started from another folder (a double click, a shortcut): its data, saves and
           settings are next to it. If there is no gamedata here but there is next to the program, work there. */
        char dir[1024], probe[1200];
        char *slash;
        FILE *here = fopen("gamedata/disc/SLUS_219.78", "rb");
        if (here != NULL) {
            fclose(here);
        } else {
            snprintf(dir, sizeof(dir), "%s", exe);
            slash = strrchr(dir, '/');
#ifdef _WIN32
            if (strrchr(dir, '\\') > slash) {
                slash = strrchr(dir, '\\');
            }
#endif
            if (slash != NULL) {
                *slash = '\0';
                snprintf(probe, sizeof(probe), "%s/gamedata/disc/SLUS_219.78", dir);
                here = fopen(probe, "rb");
                if (here != NULL) {
                    fclose(here);
                    if (chdir(dir) != 0) {
                    }
                }
            }
        }
    }
    { extern void Port_GameProfileInit(void); Port_GameProfileInit(); root = getenv("BT3_DATA"); }
    if (n > 4 && (strcmp(exe + n - 4, ".exe") == 0 || strcmp(exe + n - 4, ".EXE") == 0)) {
        exe[n - 4] = '\0'; /* Name.exe keeps its list in Name.dat */
    }
    snprintf(path, sizeof(path), "%s.dat", exe);
    list = read_file(path, &listSize);
    if (list == NULL) {
        if (gPortDataStripped == 1) {
            data_fail("this program needs the file that came with it", path);
        }
        return; /* no list: the data is linked in */
    }
    if (listSize < 16 || (memcmp(list, "BT3D", 4) != 0 && memcmp(list, "TTMD", 4) != 0)) {
        data_fail("damaged file", path);
    }
    memcpy(&count, list + 4, 4);
    memcpy(&want, list + 8, 8);
    if (listSize < 16 + (size_t)count * 16) {
        data_fail("damaged file", path);
    }
    {
        extern uint8_t *Port_ChdReadFile(const char *iso_rel, size_t *size_out);
        snprintf(path, sizeof(path), "%s/disc/SLUS_219.78", root);
        elf = read_file(path, &elfSize);
        if (elf == NULL) {
            elf = Port_ChdReadFile("SLUS_219.78", &elfSize);
        }
    }
    if (elf == NULL || elfSize < 0x34 || memcmp(elf, "\177ELF", 4) != 0) {
        data_fail("the game's program was not found", path);
    }
    {   /* the loaded sections as one image from 0x100000 */
        uint32_t shoff, sh[6];
        uint16_t shentsize, shnum;
        memcpy(&shoff, elf + 0x20, 4);
        memcpy(&shentsize, elf + 0x2E, 2);
        memcpy(&shnum, elf + 0x30, 2);
        srcSize[0] = ROM_END - ROM_BASE;
        src[0] = calloc(1, srcSize[0]);
        for (i = 0; i < shnum && (size_t)shoff + (size_t)(i + 1) * shentsize <= elfSize; i++) {
            memcpy(sh, elf + shoff + (size_t)i * shentsize, sizeof(sh)); /* name, type, flags, addr, offset, size */
            if ((sh[2] & 2) && sh[1] != 8 && sh[5] != 0 && sh[3] >= ROM_BASE && sh[3] + sh[5] <= ROM_END &&
                (size_t)sh[4] + sh[5] <= elfSize) {
                memcpy(src[0] + (sh[3] - ROM_BASE), elf + sh[4], sh[5]);
            }
        }
        free(elf);
    }
    {
        extern uint8_t *Port_ChdReadFile(const char *iso_rel, size_t *size_out);
        snprintf(path, sizeof(path), "%s/disc/BIN/DBZP.BIN", root);
        src[1] = read_file(path, &srcSize[1]);
        if (src[1] == NULL) {
            src[1] = Port_ChdReadFile("BIN/DBZP.BIN", &srcSize[1]);
        }
    }
    if (src[1] == NULL) {
        data_fail("the game's menu program was not found", path);
    }
    for (i = 0; i < count; i++) {
        uint32_t r[4]; /* address in this program, source, offset in it, length */
        const uint8_t *from;
        memcpy(r, list + 16 + (size_t)i * 16, 16);
        if (r[1] > 1 || (size_t)r[2] + r[3] > srcSize[r[1]]) {
            data_fail("damaged file (list of the game's data)", NULL);
        }
        from = src[r[1]] + r[2];
        memcpy(Port_Ptr(r[0] + bias), from, r[3]);
        for (k = 0; k < r[3]; k++) {
            hash = (hash ^ from[k]) * 0x100000001B3ull;
        }
    }
    free(src[0]);
    free(src[1]);
    free(list);
    if (hash != want) {
        extern int Port_BuildIdentity(unsigned long long *);
        extern const char *Port_BuildIdentitySummary(void);
        /* Setup records this installation's table checksum in the .dat file.
           A signed update replaces that file with the release reference. Accept
           that difference only for an exactly verified Spanish/English BT4 base,
           using the same program-file checks as online compatibility. */
        if (Port_BuildIdentity(NULL) != 1) {
            data_fail(Port_BuildIdentitySummary(), NULL);
        }
        fprintf(stderr, "bt4: release table checksum differs; verified BT4 B14 Rev2 base programs, reusing installed data\n");
    }
}

#if PORT_LOW_REGION
/* (between the GS registers at 0x12000000 and the program at 0x20000000: see the note at STACK_BASE) */
#ifdef __ANDROID__
/* Android: an app's Java heap is reserved from 0x12C00000 up, so the engine (linked at 0x03000000,
   port/tools/android.py) and this region sit in the free space below it: 0x05000000..0x0F000000. */
#define LOW_ARENA_BASE 0x05000000u
#define LOW_ARENA_SIZE 0x0A000000u
#else
#define LOW_ARENA_BASE 0x13000000u
#define LOW_ARENA_SIZE 0x0C000000u /* address space only: pages are taken as they are first used */
#endif
enum { LOW_SIZES = 256 };
PORT_HOST static uint8_t *sLowArena = NULL; /* where the region is: fixed once it is taken, not game state */
static uint8_t *sLowNext;
/* The highest the region was ever handed out to (not game state: a restored state can bring sLowNext below it).
   Above it the pages were never touched: the system's zero pages, not yet backed by memory. */
PORT_HOST static uint8_t *sLowHigh = NULL;
#ifdef _WIN32
PORT_HOST static uint8_t *sLowCommitted = NULL; /* how far the region's pages are committed (never given back) */
#endif
/* The freed blocks, a list for each size (their first word: the next one). One more entry at the end, never a size
   of its own: LOW_ODD, the freed blocks of no listed size (joined, or the rest of a split, Port_LowAlloc; or freed
   with the table of sizes full), each with its size in its second word; its size field counts the blocks freed since
   they were last joined. Game state, saved with the rest (Port_StateExtra). */
static struct { uint64_t size; void *head; } sLowList[LOW_SIZES + 1];
#define LOW_ODD (sLowList[LOW_SIZES])
static int sLowSizes;
static volatile int sLowLock;
#endif

/* For saving and restoring the game's state (port/src/gs/state.c): the port's own memory that belongs to it. The
   blocks of Port_LowAlloc hold what the game was handed by address (file handles, sound buffers), and the
   allocator's own variables say which of them are in use. Also where the game thread's stack ends. */
uint32_t Port_LowRegionSize(void) {
#if PORT_LOW_REGION
    return LOW_ARENA_SIZE;
#else
    return 0;
#endif
}

void *Port_LowAlloc(size_t size);
void Port_LowFree(void *addr);

/* A large block for the game that does not come out of its own heap (28 MB, sized for the console): the buffer of
   a stage larger than the disc's (battle_load.c). From the port's region, which is below 4 GB (the game's
   pointers are 32 bits) and is part of every saved state. As an address, not a pointer: the game's files are
   compiled with 32-bit pointers and must not be handed a host function's pointer result. 0: not available
   (the 32-bit program, whose blocks are the C library's and cannot be told from the heap's by address). */
unsigned Port_GameBigAlloc(int size) {
#if PORT_LOW_REGION
    return Port_Addr(Port_LowAlloc((size_t)size));
#else
    (void)size;
    return 0;
#endif
}

unsigned Port_GameBigCapacity(unsigned addr) {
#if PORT_LOW_REGION
    if (sLowArena != NULL && addr >= Port_Addr(sLowArena) + 64 && addr < Port_Addr(sLowNext)) {
        const uint64_t *header = (const uint64_t *)Port_Ptr(addr) - 8;
        return header[0] > 64 ? (unsigned)(header[0] - 64) : 0;
    }
#else
    (void)addr;
#endif
    return 0;
}

/* 1 if `addr` was such a block (it is given back); 0: it is the game heap's (Heap_Free goes on). */
int Port_GameBigFree(unsigned addr) {
#if PORT_LOW_REGION
    if (sLowArena != NULL && addr >= Port_Addr(sLowArena) && addr - Port_Addr(sLowArena) < LOW_ARENA_SIZE) {
        Port_LowFree(Port_Ptr(addr));
        return 1;
    }
#else
    (void)addr;
#endif
    return 0;
}

/* The character selects' viewer's memory (gs/state.c), below 4 GB and in no saved state. */
#define WORLD_ARENA_SIZE 0x3C00000u /* 60 MB of address space (BT4's select: a team of five in a row besides the one
                                     fighter): pages are taken as they are first used */
uint8_t *Port_WorldArena(size_t *size) {
    static uint8_t *arena;

#if PORT_LOW_REGION
    if (arena == NULL) {
#ifdef _WIN32
        arena = low_reserve(WORLD_ARENA_SIZE);
#else
        uint32_t at;

        for (at = 0x60000000u; at + WORLD_ARENA_SIZE <= 0xF0000000u && arena == NULL; at += 0x1000000u) {
            void *p = mmap((void *)(uintptr_t)at, WORLD_ARENA_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

            if (p == MAP_FAILED) {
                continue;
            }
            if ((uintptr_t)p + WORLD_ARENA_SIZE < 0xFFFFFFFFu) {
                arena = p;
            } else {
                munmap(p, WORLD_ARENA_SIZE);
            }
        }
#endif
    }
#endif
    *size = arena != NULL ? WORLD_ARENA_SIZE : 0;
    return arena;
}

/* The viewer left the screen: its first `used` bytes go back to the system (they read as zeros if touched again).
   Kept, the pages the select's fighters had touched stayed in the game's memory through the whole fight. */
void Port_WorldArenaRelease(uint8_t *arena, size_t used) {
#if PORT_LOW_REGION && !defined(_WIN32)
    if (arena != NULL && used != 0) {
        size_t page = (size_t)sysconf(_SC_PAGESIZE);

        madvise(arena, (used + page - 1) & ~(page - 1), MADV_DONTNEED);
    }
#else
    (void)arena;
    (void)used;
#endif
}

int Port_StateExtra(void **p, size_t *n, int max) {
    int k = 0;
#if PORT_LOW_REGION
    if (max >= 4 && sLowArena != NULL) {
        p[k] = &sLowNext; n[k++] = sizeof(sLowNext);
        p[k] = sLowList; n[k++] = sizeof(sLowList);
        p[k] = &sLowSizes; n[k++] = sizeof(sLowSizes);
        p[k] = sLowArena; n[k++] = (size_t)(sLowNext - sLowArena);
    }
#else
    (void)p; (void)n; (void)max;
#endif
    return k;
}
uint8_t *Port_GameStackTop(void) {
#if PORT_LOW_REGION
    return sGameStackTop;
#else
    return NULL;
#endif
}

/* Where the game's heap is in this process (at its PS2 address unless that was taken) and how large. */
void Port_HeapRegion(uint8_t **base, uint32_t *size) {
    *base = (uint8_t *)Port_Ptr(sHeapEnd - (HEAP_END - HEAP_BASE));
    *size = HEAP_END - HEAP_BASE;
}

/* DMA lists normally live in the game heap or the port's asset arena. Check
   other regions for static packets and stage data before following a link. */
int Port_DmaReadable(uint32_t addr, uint32_t bytes) {
    uint64_t end = (uint64_t)addr + bytes;
    if (bytes == 0) return 1;
    if (addr == 0 || end > UINT64_C(0x100000000)) return 0;
    if (addr >= sHeapEnd - (HEAP_END - HEAP_BASE) && end <= sHeapEnd) return 1;
#if PORT_LOW_REGION
    if (sLowArena != NULL && addr >= Port_Addr(sLowArena) && end <= Port_Addr(sLowNext)) return 1;
#endif
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION region;
    uintptr_t start = (uintptr_t)Port_Ptr(addr);
    return VirtualQuery((void *)start, &region, sizeof(region)) != 0 &&
           region.State == MEM_COMMIT && !(region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
           bytes <= (uintptr_t)region.BaseAddress + region.RegionSize - start;
#else
    if (addr >= 0x70000000u && end <= 0x70004000u) return 1;
#if PORT_LOW_REGION
    if (addr >= STACK_AT && end <= STACK_AT + STACK_SIZE) return 1;
#endif
    const uintptr_t pageSize = (uintptr_t)getpagesize();
    const uintptr_t start = (uintptr_t)Port_Ptr(addr);
    size_t span = (size_t)(start & (pageSize - 1)) + bytes;
    /* A DMA tag has a 16-bit quadword count. Even on 4 KB pages it can
       cover at most 257 pages, including its initial offset. */
    unsigned char pages[257];
    if (span > sizeof(pages) * pageSize) return 0;
#ifdef __APPLE__
    return mincore((void *)(start & ~(pageSize - 1)), span, (char *)pages) == 0;
#else
    return mincore((void *)(start & ~(pageSize - 1)), span, pages) == 0;
#endif
#endif
}

#if PORT_LOW_REGION
static void low_region_take(void);
#endif
int gPortScratchpadMapped; /* gs/state.c: the scratchpad is mapped at 0x70000000 (Android: only if that was free) */
__attribute__((constructor)) static void Port_MapMemory(void) {
#ifdef _WIN32
    /* The program only works at the address it was linked for (the game's pointers are 4 bytes and absolute). It
       carries no relocation table, so Windows has to load it there; should it be somewhere else all the same (a
       system set to move every program, "Mandatory ASLR", moved builds that still had the table: a crash at the
       first write, before anything was printed), say so instead of crashing. */
    if ((uintptr_t)GetModuleHandleA(NULL) != 0x20000000u) {
        static const char msg[] = "BT4decomp was loaded at a different address than the one it needs (0x20000000) and cannot run.\n"
                                  "If \"Force randomization for images (Mandatory ASLR)\" is switched on in Windows Security > App & browser "
                                  "control > Exploit protection, switch it off for this program.\n";
        HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
        DWORD done;
        if (err != NULL && err != INVALID_HANDLE_VALUE) {
            WriteFile(err, msg, sizeof(msg) - 1, &done, NULL);
        } else {
            MessageBoxA(NULL, msg, "BT4decomp", MB_OK | MB_ICONERROR);
        }
        ExitProcess(4);
    }
#endif
#if defined(__APPLE__)
    window_aligned();
#endif
    gPortStage = "reading the game's programs from gamedata";
    Port_LoadGameData();
    gPortStage = "reserving the game's memory";
#if defined(__APPLE__)
    map(STACK_BASE, STACK_SIZE, "the game thread's stack");
    low_region_take(); /* the region of Port_LowAlloc, now (see there) */
#elif PORT_LP64 && !defined(_WIN32)
#ifndef __ANDROID__
    mallopt(M_MMAP_MAX, 0);
    mallopt(M_ARENA_MAX, 1);
#endif
#ifdef __ANDROID__
    {   /* the stack: at its usual place, or anywhere free below 4 GB */
        void *p = mmap((void *)(uintptr_t)STACK_BASE, STACK_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | fixed_flag(STACK_BASE, STACK_SIZE),
                       -1, 0);
        uintptr_t at;
        if (p != (void *)(uintptr_t)STACK_BASE) {
            if (p != MAP_FAILED) {
                munmap(p, STACK_SIZE);
            }
            p = MAP_FAILED;
            for (at = 0x02000000u; at + STACK_SIZE <= 0xFF000000u && p == MAP_FAILED; at += 0x01000000u) {
                p = mmap((void *)at, STACK_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
                if (p != MAP_FAILED && p != (void *)at) {
                    munmap(p, STACK_SIZE);
                    p = MAP_FAILED;
                }
            }
            if (p == MAP_FAILED) {
                fprintf(stderr, "bt3: no room below 4 GB for the game thread's stack\n");
                exit(2);
            }
            fprintf(stderr, "bt3: the game thread's stack is at %p\n", p);
        }
        sStackBase = (uint32_t)(uintptr_t)p;
    }
#else
    map(STACK_BASE, STACK_SIZE, "the game thread's stack");
#endif
    low_region_take(); /* the region of Port_LowAlloc, now (see there) */
#endif
#if PORT_LP64 && defined(_WIN32)
    low_region_take();
#endif
    map_heap();
#ifndef __ANDROID__ /* (Android: arrays in the engine, above) */
    map(0x10000000u, 0x10000, "the hardware registers");
    map(0x12000000u, 0x2000, "the GS registers");
#endif
#ifdef __ANDROID__
    /* The game addresses no memory there itself (its 0x70000000 words are DMA tags), and in an Android app's process
       the system's boot image is often mapped around that address: taken if free, not required. */
    if (mmap((void *)(uintptr_t)0x70000000u, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) !=
        (void *)(uintptr_t)0x70000000u) {
        fprintf(stderr, "bt3: the scratchpad's address is taken (not needed)\n");
    } else {
        gPortScratchpadMapped = 1;
    }
#else
    map(0x70000000u, 0x4000, "the scratchpad");
    gPortScratchpadMapped = 1;
#endif
    gPortStage = "memory ready, before the program's main";
}

/* The game's malloc (include/port_compat.h renames it): a bump allocator over the heap region, 16-byte aligned. */
void *Port_Malloc(uint32_t size) {
    uint32_t p = (sHeapNext + 15) & ~15u;

    if (size > sHeapEnd - p) {
        fprintf(stderr, "bt3: malloc(0x%X) does not fit in the game heap\n", size);
        exit(2);
    }
    sHeapNext = p + size;
    return Port_Ptr(p);
}

/* Memory the port hands to the game by address (file handles, the "second processor's" memory): zeroed, and below
   4 GB in the 64-bit build, where the game keeps such an address in 4 bytes. The C library's malloc is not safe
   for this there: it moves to mappings far above 4 GB whenever the break area cannot grow. */
#if PORT_LOW_REGION
/* Takes the region of Port_LowAlloc. At the program's start (Port_MapMemory), before anything else can sit at its
   address and before any state is saved: a state restored to before the region existed would otherwise take it a
   second time, somewhere else. */
static void low_region_take(void) {
#ifdef _WIN32
        /* address space only (reserved); pages are committed as the region is used, below */
        sLowArena = VirtualAlloc((void *)(uintptr_t)LOW_ARENA_BASE, LOW_ARENA_SIZE, MEM_RESERVE | MEM_WRITE_WATCH, PAGE_READWRITE);
        if (sLowArena == NULL) {
            sLowArena = low_reserve(LOW_ARENA_SIZE);
        }
        if (sLowArena == NULL) {
            fprintf(stderr, "bt3: no room below 2 GB for the port's own blocks\n");
            exit(2);
        }
        sLowCommitted = sLowArena;
#elif defined(__APPLE__)
        sLowArena = map_at(LOW_ARENA_BASE, LOW_ARENA_SIZE); /* (pages are only taken as they are first used) */
        if (sLowArena == NULL) {
            fprintf(stderr, "bt3: the window has no room for the port's own blocks\n");
            exit(2);
        }
#else
        sLowArena = mmap((void *)(uintptr_t)LOW_ARENA_BASE, LOW_ARENA_SIZE, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | fixed_flag(LOW_ARENA_BASE, LOW_ARENA_SIZE), -1, 0);
        if (sLowArena == MAP_FAILED || sLowArena != (uint8_t *)(uintptr_t)LOW_ARENA_BASE) { /* taken: anywhere below 4 GB */
#ifdef MAP_32BIT
            sLowArena = mmap(NULL, LOW_ARENA_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_32BIT, -1, 0);
#else
            /* (no MAP_32BIT on arm64: try fixed addresses below 4 GB, 16 MB apart) */
            uintptr_t at;
            sLowArena = MAP_FAILED;
            for (at = 0x02000000u; at + LOW_ARENA_SIZE <= 0xFF000000u && sLowArena == MAP_FAILED; at += 0x01000000u) {
                sLowArena = mmap((void *)at, LOW_ARENA_SIZE, PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
                if (sLowArena != MAP_FAILED && sLowArena != (uint8_t *)at) {
                    munmap(sLowArena, LOW_ARENA_SIZE);
                    sLowArena = MAP_FAILED;
                }
            }
#endif
        }
        if (sLowArena == MAP_FAILED) {
            fprintf(stderr, "bt3: no memory below 4 GB for the port's own blocks\n");
            exit(2);
        }
#endif
        sLowNext = sLowArena;
}

#endif

/* The allocator's variables are the game's state to a saved state, but the viewer's world must leave them alone: other
   threads allocate while it is in (gs/state.c takes this lock around what it puts back). */
void *Port_WorldLowLockVar(size_t *n) {
#if PORT_LOW_REGION
    *n = sizeof(sLowLock);
    return (void *)&sLowLock;
#else
    *n = 0;
    return NULL;
#endif
}

void Port_WorldLowLock(int on) {
#if PORT_LOW_REGION
    if (on) {
        while (__sync_lock_test_and_set(&sLowLock, 1)) {
        }
    } else {
        __sync_lock_release(&sLowLock);
    }
#else
    (void)on;
#endif
}

#if PORT_LOW_REGION
/* ---- When the region is full (Port_LowAlloc). Freed blocks are kept by size and reused by a request of that exact
   size, so after a long session the region was all small freed blocks of many sizes: a TECNO KL4 (1.1.0) stopped
   with 120 MB freed, in 84 sizes, and no block of the 8.5 MB a stage asked for. Before giving up, the freed blocks
   that lie next to each other are joined, the ones at the top of what was handed out go back to it, and a block
   larger than the request is split (its rest stays free). Only on that path: until the region is full nothing
   changes, so neither do the addresses of a session. ---- */
enum { LOW_RUNS_MAX = 32768 };
static struct LowRun { uint8_t *at; uint64_t size; } sLowRuns[LOW_RUNS_MAX]; /* (scratch of low_coalesce only) */

static int low_run_cmp(const void *a, const void *b) {
    const uint8_t *x = ((const struct LowRun *)a)->at, *y = ((const struct LowRun *)b)->at;
    return x < y ? -1 : x > y;
}

/* A freed block into the list of its size, or the odd ones' (LOW_ODD) when no list has its size: no size is ever
   added here, so neither joined blocks nor the rests of splits fill the table of sizes. With sLowLock held. */
static void low_list_push(uint8_t *at, uint64_t size) {
    int i;
    for (i = 0; i < sLowSizes && sLowList[i].size != size; i++) {
    }
    if (i < sLowSizes) {
        *(void **)at = sLowList[i].head;
        sLowList[i].head = at;
    } else {
        ((void **)at)[0] = LOW_ODD.head;
        ((uint64_t *)at)[1] = size;
        LOW_ODD.head = at;
    }
}

/* Joins neighbouring freed blocks and gives the top ones back to the end of what is handed out. 1 if anything was
   joined or given back. Only when blocks were freed since the last time (counted in LOW_ODD.size, game state: the
   same choice after a restored state). With sLowLock held. */
static int low_coalesce(void) {
    int n = 0, i, k, joined = 0;
    void *q;
    if (LOW_ODD.size == 0) {
        return 0;
    }
    for (i = 0; i <= sLowSizes; i++) {
        int list = i < sLowSizes ? i : LOW_SIZES;
        for (q = sLowList[list].head; q != NULL; q = *(void **)q) {
            if (n == LOW_RUNS_MAX) {
                return 0; /* (too many to sort here: as before) */
            }
            sLowRuns[n].at = q;
            sLowRuns[n].size = list == LOW_SIZES ? ((uint64_t *)q)[1] : sLowList[list].size;
            n++;
        }
    }
    LOW_ODD.size = 0;
    if (n == 0) {
        return 0;
    }
    qsort(sLowRuns, (size_t)n, sizeof(sLowRuns[0]), low_run_cmp);
    for (i = 0, k = 0; i < n; i++) {
        if (k > 0 && sLowRuns[k - 1].at + sLowRuns[k - 1].size == sLowRuns[i].at) {
            sLowRuns[k - 1].size += sLowRuns[i].size;
            joined++;
        } else {
            sLowRuns[k++] = sLowRuns[i];
        }
    }
    n = k;
    while (n > 0 && sLowRuns[n - 1].at + sLowRuns[n - 1].size == sLowNext) {
        sLowNext = sLowRuns[n - 1].at;
        n--;
        joined++;
    }
    if (!joined) {
        return 0; /* (the lists as they were) */
    }
    for (i = 0; i < sLowSizes; i++) {
        sLowList[i].head = NULL;
    }
    LOW_ODD.head = NULL;
    for (i = n - 1; i >= 0; i--) { /* (the lowest address first in each list) */
        low_list_push(sLowRuns[i].at, sLowRuns[i].size);
    }
    return joined;
}
#endif

static void *low_region_alloc_class(size_t size, int preview) {
#if PORT_LOW_REGION
    {
        /* (the viewer's world, on its own thread: its memory, zeroed as this function's is) */
        extern unsigned Port_WorldAlloc(int size, unsigned align);
        extern int Port_WorldInHere(void);

        if (Port_WorldInHere()) {
            unsigned world = Port_WorldAlloc((int)size, 64);

            if (world != 0) {
                memset(Port_Ptr(world), 0, size);
                return Port_Ptr(world);
            }
        }
    }
    /* From one region at a fixed address, handed out in order, freed blocks reused by size (last freed first).
       The addresses end up in the game's memory (file handles, sound buffers); with the system choosing them they
       differed from run to run, and so did the game's state. This way they depend only on the order of the
       requests. */
    /* Native fighter resources request 64-byte alignment. Keep the allocation
       header in a full cache line so every returned buffer honors that. */
    size_t total = (size + 64 + 255) & ~(size_t)255;
    uint64_t *p = NULL;
    int i;

    if (total > 4096) {
        total = (total + 4095) & ~(size_t)4095;
    }
    if ((long long)size < 0) { /* (a size read from the disc: seen with images of 3400 files in the first archive; LastRun.kt tells the player) */
        fprintf(stderr, "bt3: the game data asks for %lld bytes: this is not the unmodified USA release\n", (long long)size);
        exit(2);
    }
    while (__sync_lock_test_and_set(&sLowLock, 1)) {
    }
    if (sLowArena == NULL) {
        low_region_take();
    }
    int coalesced = 0;
again:
    for (i = 0; i < sLowSizes; i++) {
        if (sLowList[i].size == total && sLowList[i].head != NULL) {
            p = sLowList[i].head;
            sLowList[i].head = *(void **)p;
            memset(p, 0, total);
            break;
        }
    }
    if (p == NULL) {
        static size_t limit; /* BT3_LOW_LIMIT_MB=<n> (testing): the region ends after n MB, to reach "full" quickly */
        if (limit == 0) {
            const char *e = getenv("BT3_LOW_LIMIT_MB");
            limit = e != NULL && atoi(e) > 0 && (size_t)atoi(e) << 20 < LOW_ARENA_SIZE ? (size_t)atoi(e) << 20 : LOW_ARENA_SIZE;
        }
        /* Preview is optional. Leave space for handles and the next fighter.
           Reserve a free-list entry now so even a full table cannot lose this block. */
        if (preview) {
            int slot;
            if ((size_t)(sLowArena + limit - sLowNext) < total + (16u<<20)) {
                __sync_lock_release(&sLowLock);
                return NULL;
            }
            for(slot=0;slot<sLowSizes && sLowList[slot].size!=total;++slot){}
            if(slot==sLowSizes){
                if(slot==LOW_SIZES){__sync_lock_release(&sLowLock);return NULL;}
                sLowList[slot].size=total;sLowList[slot].head=NULL;++sLowSizes;
            }
        }
        if ((size_t)(sLowArena + limit - sLowNext) < total || sLowNext > sLowArena + limit) {
            /* The region is full, and freed blocks are only reused by a request of their exact size: before giving
               up, the smallest freed block that holds this one, whole (a game closed by the memory it had freed). */
            uint64_t freeBytes = 0, best = 0;
            int at = -1;
            if (!coalesced) {
                static unsigned times;
                coalesced = 1;
                if (low_coalesce()) {
                    times++;
                    if (times <= 20) {
                        fprintf(stderr, "bt3: memory: the region was full; freed blocks next to each other were joined (%u)\n", times);
                    }
                    goto again;
                }
            }
            void **oddAt = NULL; /* (the link that points at the best odd block, when that is the one) */
            for (i = 0; i < sLowSizes; i++) {
                void *q;
                for (q = sLowList[i].head; q != NULL; q = *(void **)q) {
                    freeBytes += sLowList[i].size;
                }
                if (sLowList[i].head != NULL && sLowList[i].size >= total && (at < 0 || sLowList[i].size < best)) {
                    at = i;
                    best = sLowList[i].size;
                }
            }
            {
                void **link;
                for (link = &LOW_ODD.head; *link != NULL; link = (void **)*link) {
                    uint64_t has = ((uint64_t *)*link)[1];
                    freeBytes += has;
                    if (has >= total && (at < 0 || has < best)) {
                        at = LOW_SIZES;
                        best = has;
                        oddAt = link;
                    }
                }
            }
            if (at >= 0) {
                static unsigned told;
                if (++told <= 20 || told % 1000 == 0) {
                    fprintf(stderr, "bt3: memory: the region is full; %zu bytes come from a freed block of %llu (%u)\n", size, (unsigned long long)best, told);
                }
                if (at == LOW_SIZES) {
                    p = *oddAt;
                    *oddAt = *(void **)p;
                } else {
                    p = sLowList[at].head;
                    sLowList[at].head = *(void **)p;
                }
                if (best >= total + 4096) { /* (split: the rest stays free) */
                    low_list_push((uint8_t *)p + total, best - total);
                    best = total;
                }
                memset(p, 0, (size_t)best);
                p[0] = best;
                __sync_lock_release(&sLowLock);
                return p + 8;
            }
            fprintf(stderr, "bt3: no memory below 4 GB for %zu bytes (%llu bytes freed, in %d sizes, none large enough)\n", size, (unsigned long long)freeBytes, sLowSizes);
            fflush(stderr);
            _Exit(2); /* (not exit: the other threads still run, and the C++ objects' ends raced them, 1.1.0) */
        }
        p = (uint64_t *)sLowNext;
        sLowNext += total;
#ifdef _WIN32
        if (sLowNext > sLowCommitted) { /* commit what is new, a megabyte at a time */
            size_t grow = ((size_t)(sLowNext - sLowCommitted) + 0xFFFFF) & ~(size_t)0xFFFFF;
            if ((size_t)(sLowArena + LOW_ARENA_SIZE - sLowCommitted) < grow) {
                grow = (size_t)(sLowArena + LOW_ARENA_SIZE - sLowCommitted);
            }
            if (VirtualAlloc(sLowCommitted, grow, MEM_COMMIT, PAGE_READWRITE) == NULL) {
                if(preview){sLowNext-=total;__sync_lock_release(&sLowLock);return NULL;}
                fprintf(stderr, "bt3: no memory for the port's own blocks\n");
                exit(2);
            }
            sLowCommitted += grow;
        }
#endif
        /* cleared: after the game's state was restored to an earlier moment, the memory above the restored end
           of the region still holds the blocks of the frames that were undone (a file handle with its read
           position, which made the re-run frame's read loop spin for ever). Only that part: what lies above the
           highest point ever handed out is still zero, and clearing it would make the system back every page of
           a large buffer at once (the Tag Team mod's two 16 MB display lists, a stage's buffer) when the game
           uses a fraction of it: memory a phone does not have to spare. */
        if (sLowHigh == NULL || sLowHigh < sLowArena) {
            sLowHigh = sLowArena;
        }
        if ((uint8_t *)p < sLowHigh) {
            memset(p, 0, (size_t)((sLowHigh < sLowNext ? sLowHigh : sLowNext) - (uint8_t *)p));
        }
        if (sLowNext > sLowHigh) {
            if ((size_t)(sLowNext - sLowArena) / 0x1000000 != (size_t)(sLowHigh - sLowArena) / 0x1000000) {
                fprintf(stderr, "bt3: memory: the port's region has %zu of %u MB handed out\n",
                        (size_t)(sLowNext - sLowArena) >> 20, (unsigned)(LOW_ARENA_SIZE >> 20));
            }
            sLowHigh = sLowNext;
        }
    }
    p[0] = total;
    __sync_lock_release(&sLowLock);
    return p + 8;
#else
    return calloc(1, size);
#endif
}

void *Port_LowAlloc(size_t size) { return low_region_alloc_class(size,0); }

/* Preview files vary by sectors. Use one reusable class for stock maps and
   two larger ones for mods. Only the normal low-region snapshot owns them. */
unsigned Port_GamePreviewAlloc(int size) {
#if PORT_LOW_REGION
    if(size>0 && size<=(32<<20)){
        size_t cap=size<=(8<<20)?8u<<20:size<=(16<<20)?16u<<20:32u<<20;
        void *p=low_region_alloc_class(cap,1);
        if(p)return Port_Addr(p);
    }
#endif
    return 0;
}

void Port_LowFree(void *addr) {
    {
        extern int Port_WorldOwns(unsigned addr);

        if (addr != NULL && Port_WorldOwns(Port_Addr(addr))) {
            return;
        }
    }
#if PORT_LOW_REGION
    if (addr != NULL) {
        uint64_t *p = (uint64_t *)addr - 8, total = p[0];
        int i;
        while (__sync_lock_test_and_set(&sLowLock, 1)) {
        }
        for (i = 0; i < sLowSizes && sLowList[i].size != total; i++) {
        }
        if (i == sLowSizes && sLowSizes < LOW_SIZES) {
            sLowList[sLowSizes].size = total;
            sLowList[sLowSizes].head = NULL;
            sLowSizes++;
        }
        if (i < sLowSizes) {
            *(void **)p = sLowList[i].head;
            sLowList[i].head = p;
        } else { /* (the table of sizes full: with the odd ones; it was simply not reused) */
            ((void **)p)[0] = LOW_ODD.head;
            p[1] = total;
            LOW_ODD.head = p;
        }
        LOW_ODD.size++;
        __sync_lock_release(&sLowLock);
    }
#else
    free(addr);
#endif
}
