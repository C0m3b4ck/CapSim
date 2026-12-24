#!/bin/sh
# Cross-build CapSim for Windows against the vendored FLTK 1.3.11.
#
# Usage:
#   ./compile_windows.sh [target]
#
# Targets:
#   x64          modern 64-bit Windows, Vista+      (_WIN32_WINNT=0x0600)  [default]
#   x64-legacy   64-bit Windows XP / Server 2003 era (winnt 0x0502, subsystem 5.2)
#   x86-legacy   32-bit Windows 2000+                (winnt 0x0500, subsystem 5.0)
#
# Environment overrides:
#   WINDOWS_TRIPLE, WINDOWS_WINNT, WINDOWS_SUBSYSTEM_MAJOR, WINDOWS_SUBSYSTEM_MINOR,
#   OUT, DEPS, FLTK_SOURCE, JOBS
#
# FLTK is cross-compiled once per (triple, winnt) into $DEPS and reused; only the
# CapSim sources are recompiled each run. Result is a fully static .exe (no DLL
# dependencies beyond the OS).
set -e
cd "$(dirname "$0")"

TARGET="${1:-x64}"
DEPS="${DEPS:-$PWD/.win-deps}"
FLTK_SOURCE="${FLTK_SOURCE:-$PWD/external_libraries/fltk-1.3.11}"
JOBS="${JOBS:-$(nproc)}"

case "$TARGET" in
  x64)
    : "${WINDOWS_TRIPLE:=x86_64-w64-mingw32}"
    : "${WINDOWS_WINNT:=0x0600}"
    : "${WINDOWS_SUBSYSTEM_MAJOR:=6}"
    : "${WINDOWS_SUBSYSTEM_MINOR:=0}"
    : "${OUT:=$PWD/build/CapSim-x64.exe}"
    NEEDS_GTHR_SHIM=0
    ;;
  x64-legacy)
    : "${WINDOWS_TRIPLE:=x86_64-w64-mingw32}"
    : "${WINDOWS_WINNT:=0x0502}"
    : "${WINDOWS_SUBSYSTEM_MAJOR:=5}"
    : "${WINDOWS_SUBSYSTEM_MINOR:=2}"
    : "${OUT:=$PWD/build/CapSim-x64-legacy.exe}"
    NEEDS_GTHR_SHIM=1
    ;;
  x86-legacy)
    : "${WINDOWS_TRIPLE:=i686-w64-mingw32}"
    : "${WINDOWS_WINNT:=0x0500}"
    : "${WINDOWS_SUBSYSTEM_MAJOR:=5}"
    : "${WINDOWS_SUBSYSTEM_MINOR:=0}"
    : "${OUT:=$PWD/build/CapSim-x86.exe}"
    NEEDS_GTHR_SHIM=1
    ;;
  *)
    echo "error: unknown target '$TARGET' (expected x64, x64-legacy, or x86-legacy)" >&2
    exit 1
    ;;
esac

case "$WINDOWS_TRIPLE" in
  x86_64-*)    WINDOWS_PROCESSOR=x86_64 ;;
  i686-*|i386-*) WINDOWS_PROCESSOR=i386 ;;
  *)           WINDOWS_PROCESSOR="$WINDOWS_TRIPLE" ;;
esac

CC="${WINDOWS_TRIPLE}-gcc"
CXX="${WINDOWS_TRIPLE}-g++"
WINDRES="${WINDOWS_TRIPLE}-windres"
AR="${WINDOWS_TRIPLE}-ar"

for tool in "$CC" "$CXX" "$WINDRES" "$AR" cmake; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: required tool not found: $tool" >&2; exit 1; }
done

if [ ! -f "$FLTK_SOURCE/CMakeLists.txt" ] || [ ! -f "$FLTK_SOURCE/FL/Fl.H" ]; then
  echo "error: vendored FLTK source not found at $FLTK_SOURCE" >&2
  exit 1
fi

FLTK_DIR="$DEPS/fltk-${WINDOWS_TRIPLE}-winnt${WINDOWS_WINNT#0x}"
TOOLCHAIN_FILE="$DEPS/toolchain-${WINDOWS_TRIPLE}.cmake"
mkdir -p "$DEPS" build

# ---------------------------------------------------------------------------
# 1. Cross-build the vendored FLTK 1.3.11 (static) if not already built.
#    Defaults already give a lean static build; we only force the winnt level,
#    skip the test programs, and keep the bundled JPEG/PNG/ZLIB (no cross deps).
# ---------------------------------------------------------------------------
if [ ! -f "$FLTK_DIR/lib/libfltk.a" ]; then
  echo "==> Building FLTK 1.3.11 for $WINDOWS_TRIPLE (winnt $WINDOWS_WINNT)"
  cat > "$TOOLCHAIN_FILE" <<EOF
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR $WINDOWS_PROCESSOR)
set(CMAKE_C_COMPILER $CC)
set(CMAKE_CXX_COMPILER $CXX)
set(CMAKE_RC_COMPILER $WINDRES)
set(CMAKE_FIND_ROOT_PATH /usr/$WINDOWS_TRIPLE)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
EOF
  cmake -S "$FLTK_SOURCE" -B "$FLTK_DIR" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="-D_WIN32_WINNT=$WINDOWS_WINNT" \
    -DCMAKE_CXX_FLAGS="-D_WIN32_WINNT=$WINDOWS_WINNT" \
    -DOPTION_BUILD_SHARED_LIBS=OFF \
    -DFLTK_BUILD_TEST=OFF \
    -DFLTK_BUILD_EXAMPLES=OFF
  cmake --build "$FLTK_DIR" --target fltk --parallel "$JOBS"
fi

# ---------------------------------------------------------------------------
# 1b. Win2000/XP compatibility shim (legacy targets only).
#     mingw-w64's libstdc++ routes std::condition_variable through the
#     __gthr_win32_cond_* hooks. Their default implementation (gthr-win32-cond.o
#     in libgcc) imports Vista-only Condition Variable APIs
#     (InitializeConditionVariable / SleepConditionVariableCS / Wake*), which
#     Win2000 and XP lack - the PE loader would refuse to start the .exe even
#     though CapSim is single-threaded and never calls them. These Win2000-safe
#     implementations (Win32 auto-reset events + critical sections) are linked
#     ahead of libgcc so the Vista-based object is never pulled in.
#     Mirrors CarCalc's proven legacy shim.
# ---------------------------------------------------------------------------
SHIM_OBJS=""
if [ "$NEEDS_GTHR_SHIM" = "1" ]; then
  SHIM_DIR="$DEPS/gthr-${WINDOWS_TRIPLE}"
  SHIM_SRC="$SHIM_DIR/win2000_gthr_shim.cxx"
  if [ ! -f "$SHIM_DIR/gthr-win32.o" ] || [ ! -f "$SHIM_DIR/win2000_gthr_shim.o" ]; then
    echo "==> Preparing Win2000/XP gthread shim for $WINDOWS_TRIPLE"
    mkdir -p "$SHIM_DIR"
    cat > "$SHIM_SRC" <<'EOF'
#include <stdio.h>
#include <time.h>
#include <windows.h>

// IAT-slot label helper. x86 mingw prepends a leading underscore to C
// symbols (so _wgetenv's IAT slot is __imp___wgetenv); x64 mingw does not
// (__imp__wgetenv). The __asm__ label must byte-match the undefined symbol
// the linker sees in fl_utf8.o / gthr-win32.o, so pick the spelling per arch.
#ifdef __x86_64__
#define W2K_IAT(name) __asm__("__imp__" #name)
#else
#define W2K_IAT(name) __asm__("__imp___" #name)
#endif

extern "C" {

struct Win2kCondVar {
    void *Ptr;
};

struct Win2kCriticalSection {
    void *DebugInfo;
    int LockCount;
    int RecursionCount;
    void *OwningThread;
    void *LockSemaphore;
    void *SpinCount;
};

void __gthr_win32_cond_init_function(Win2kCondVar *cond) {
    if (!cond) return;
    cond->Ptr = CreateEventA(nullptr, FALSE, FALSE, nullptr);
}

int __gthr_win32_cond_broadcast(Win2kCondVar *cond) {
    return cond && cond->Ptr && SetEvent(static_cast<HANDLE>(cond->Ptr)) ? 0 : -1;
}

int __gthr_win32_cond_signal(Win2kCondVar *cond) {
    return cond && cond->Ptr && SetEvent(static_cast<HANDLE>(cond->Ptr)) ? 0 : -1;
}

int __gthr_win32_cond_wait(Win2kCondVar *cond, Win2kCriticalSection *mutex) {
    if (!cond || !cond->Ptr || !mutex) return -1;
    LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION *>(mutex));
    DWORD result = WaitForSingleObject(static_cast<HANDLE>(cond->Ptr), INFINITE);
    EnterCriticalSection(reinterpret_cast<CRITICAL_SECTION *>(mutex));
    return result == WAIT_OBJECT_0 ? 0 : -1;
}

int __gthr_win32_cond_timedwait(Win2kCondVar *cond, Win2kCriticalSection *mutex,
                                const timespec *abs_time) {
    if (!cond || !cond->Ptr || !mutex || !abs_time) return -1;

    FILETIME filetime = {};
    GetSystemTimeAsFileTime(&filetime);
    ULARGE_INTEGER now = {};
    now.LowPart = filetime.dwLowDateTime;
    now.HighPart = filetime.dwHighDateTime;

    ULARGE_INTEGER target = {};
    target.QuadPart = (static_cast<ULONGLONG>(abs_time->tv_sec) + 11644473600ULL) * 10000000ULL
                    + static_cast<ULONGLONG>(abs_time->tv_nsec) / 100ULL;

    DWORD wait_ms = 0;
    if (target.QuadPart > now.QuadPart)
        wait_ms = static_cast<DWORD>((target.QuadPart - now.QuadPart) / 10000ULL);

    LeaveCriticalSection(reinterpret_cast<CRITICAL_SECTION *>(mutex));
    DWORD result = WaitForSingleObject(static_cast<HANDLE>(cond->Ptr), wait_ms);
    EnterCriticalSection(reinterpret_cast<CRITICAL_SECTION *>(mutex));
    return result == WAIT_OBJECT_0 ? 0 : 1;
}

// ------------------------------------------------------------------
// Win2000/XP-safe GetThreadId stub.
// libgcc's gthr-win32.o implements __gthr_win32_equal() by calling the
// Vista-only GetThreadId() twice to compare two thread handles. Win2000
// and XP lack GetThreadId, so the PE loader would refuse to start the
// .exe ("procedure entry point GetThreadId could not be located").
// CapSim is single-threaded and never calls __gthr_win32_equal, but the
// unresolved reference still forces a kernel32.dll!GetThreadId import.
// By defining the IAT-slot symbol (__imp__GetThreadId@4) here we make
// gthr-win32.o's reference defined, so the linker binds it to this stub
// instead of pulling libkernel32.a's GetThreadId member.
// ------------------------------------------------------------------
typedef unsigned long(__stdcall *PFN_GetThreadId)(void *);

unsigned long __stdcall win2k_GetThreadId(void *Thread) {
    (void)Thread;  // Win2000 has no supported way to map a thread handle to
                   // an id without the Vista API. CapSim is single-threaded,
                   // so the current thread id is the only one that occurs.
    return static_cast<unsigned long>(GetCurrentThreadId());
}

// The IAT pointer gthr-win32.o loads from. Defining it here satisfies
// gthr-win32.o's reference and prevents the kernel32!GetThreadId import.
// x64 has no stdcall @bytes decoration and no leading underscore.
#ifdef __x86_64__
PFN_GetThreadId win2k_GetThreadId_iat __asm__("__imp_GetThreadId") = win2k_GetThreadId;
#else
PFN_GetThreadId win2k_GetThreadId_iat
    __asm__("__imp__GetThreadId@4") = win2k_GetThreadId;
#endif

// ------------------------------------------------------------------
// Win2000-safe wide-char CRT stubs.
// FLTK 1.3's fl_utf8.cxx wraps the MSVCRT wide-char file/environment
// entry points (_wgetenv, _wfopen, _wstat32, ...). CapSim performs no
// file or environment I/O and never constructs the FLTK widgets that
// reach those wrappers (image decoders, Fl_File_Chooser, Fl_Help_View,
// Fl_Preferences), so none of them can execute. Windows 2000's msvcrt.dll
// is not guaranteed to export every one of them, and a single unresolved
// import stops the .exe at load time. Defining the __imp_ IAT slots here
// binds fl_utf8.o's references to these local stubs instead of emitting
// msvcrt.dll imports - the same IAT-override technique as GetThreadId.
// ------------------------------------------------------------------
typedef wchar_t *(*PFN_wgetenv)(const wchar_t *);
wchar_t *win2k_wgetenv(const wchar_t *) { return nullptr; }
PFN_wgetenv win2k_wgetenv_iat W2K_IAT(wgetenv) = win2k_wgetenv;

typedef int (*PFN_wopen)(const wchar_t *, int, int);
int win2k_wopen(const wchar_t *, int, int) { return -1; }
PFN_wopen win2k_wopen_iat W2K_IAT(wopen) = win2k_wopen;

typedef FILE *(*PFN_wfopen)(const wchar_t *, const wchar_t *);
FILE *win2k_wfopen(const wchar_t *, const wchar_t *) { return nullptr; }
PFN_wfopen win2k_wfopen_iat W2K_IAT(wfopen) = win2k_wfopen;

typedef int (*PFN_wchmod)(const wchar_t *, int);
int win2k_wchmod(const wchar_t *, int) { return -1; }
PFN_wchmod win2k_wchmod_iat W2K_IAT(wchmod) = win2k_wchmod;

typedef int (*PFN_waccess)(const wchar_t *, int);
int win2k_waccess(const wchar_t *, int) { return -1; }
PFN_waccess win2k_waccess_iat W2K_IAT(waccess) = win2k_waccess;

// stat: x86 references _wstat32, x64 references _wstat64i32 - different
// names, not merely different underscore counts.
typedef int (*PFN_wstat32)(const wchar_t *, void *);
int win2k_wstat32(const wchar_t *, void *) { return -1; }
#ifdef __x86_64__
PFN_wstat32 win2k_wstat32_iat W2K_IAT(wstat64i32) = win2k_wstat32;
#else
PFN_wstat32 win2k_wstat32_iat W2K_IAT(wstat32) = win2k_wstat32;
#endif

typedef wchar_t *(*PFN_wgetcwd)(wchar_t *, int);
wchar_t *win2k_wgetcwd(wchar_t *, int) { return nullptr; }
PFN_wgetcwd win2k_wgetcwd_iat W2K_IAT(wgetcwd) = win2k_wgetcwd;

typedef int (*PFN_wunlink)(const wchar_t *);
int win2k_wunlink(const wchar_t *) { return -1; }
PFN_wunlink win2k_wunlink_iat W2K_IAT(wunlink) = win2k_wunlink;

typedef int (*PFN_wmkdir)(const wchar_t *);
int win2k_wmkdir(const wchar_t *) { return -1; }
PFN_wmkdir win2k_wmkdir_iat W2K_IAT(wmkdir) = win2k_wmkdir;

typedef int (*PFN_wrmdir)(const wchar_t *);
int win2k_wrmdir(const wchar_t *) { return -1; }
PFN_wrmdir win2k_wrmdir_iat W2K_IAT(wrmdir) = win2k_wrmdir;

typedef int (*PFN_wrename)(const wchar_t *, const wchar_t *);
int win2k_wrename(const wchar_t *, const wchar_t *) { return -1; }
PFN_wrename win2k_wrename_iat W2K_IAT(wrename) = win2k_wrename;

// fl_execvp (fl_utf8.cxx) wraps _execvp, but nothing in FLTK or CapSim
// calls fl_execvp, and _execvp is not a standard MSVCRT export (Windows
// uses _spawn*). CarCalc's proven Win2000 exe does not import it either.
// Dead code - stub it so no msvcrt import is emitted.
typedef int (*PFN_execvp)(const char *, char *const *);
int win2k_execvp(const char *, char *const *) { return -1; }
PFN_execvp win2k_execvp_iat W2K_IAT(execvp) = win2k_execvp;

} // extern "C"
EOF
    LIBGCC="$("$CXX" -print-file-name=libgcc.a)"
    if [ ! -f "$LIBGCC" ]; then
      echo "error: libgcc not found: $LIBGCC" >&2
      exit 1
    fi
    (cd "$SHIM_DIR" && "$AR" x "$LIBGCC" gthr-win32.o)
    "$CXX" -O2 -D_WIN32_WINNT="$WINDOWS_WINNT" -c "$SHIM_SRC" -o "$SHIM_DIR/win2000_gthr_shim.o"
  fi
  SHIM_OBJS="$SHIM_DIR/gthr-win32.o $SHIM_DIR/win2000_gthr_shim.o"
fi

# ---------------------------------------------------------------------------
# 2. Compile + link CapSim against the freshly built static FLTK.
#    -Isrc -I.            : CapSim headers (canvas.h, sim.h, capsim_ui.h)
#    -I$FLTK_SOURCE       : FL/*.H public headers
#    -I$FLTK_DIR          : generated config.h / abi-version.h
#    capsim_ui.cxx is included so the FLUID-generated UI is linked in; the
#    current hand-built main.cpp simply doesn't reference it yet.
# ---------------------------------------------------------------------------
echo "==> Linking $OUT"
"$CXX" -O2 -std=c++17 -static -static-libgcc -static-libstdc++ -mwindows \
  -D_WIN32_WINNT="$WINDOWS_WINNT" -DWIN32 \
  -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -D_FILE_OFFSET_BITS=64 \
  -Isrc -I. -I"$FLTK_SOURCE" -I"$FLTK_DIR" \
  $SHIM_OBJS \
  src/main.cpp src/sim.cpp src/scale.cpp src/canvas.cpp capsim_ui.cxx \
  "$FLTK_DIR/lib/libfltk.a" \
  -Wl,--major-subsystem-version,"$WINDOWS_SUBSYSTEM_MAJOR" \
  -Wl,--minor-subsystem-version,"$WINDOWS_SUBSYSTEM_MINOR" \
  -lgdi32 -luser32 -lkernel32 -lcomctl32 -lole32 -lws2_32 -ladvapi32 \
  -lshell32 -luuid -lopengl32 -lglu32 -lwinmm \
  -o "$OUT"

echo "built $OUT"