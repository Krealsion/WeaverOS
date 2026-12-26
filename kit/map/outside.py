"""outside: what a name that no source here has stands for: a file, a window, the clock. `kind(name)` gives the word for it, "" for what reaches nothing
outside of the function (arithmetic, memory, the compiler's own help), and None for one that this table does not know, which is then said to be so.
"""
import re

#: The first that fits counts.
KINDS = [
    ("other parts, by messages", r"zh_\w+|loom::(Mail::(send|answer|ask|publish|emit|say|tell)|Bus::(send|publish|ask|post))\w*(<.*>)?"),
    ("the clock", r"Get(System|Local|Message)Time\w*|GetTickCount(64)?|(Get|Set)TimeZone\w*|SDL_TimeToDateTime|QueryPerformance\w+|QueryUnbiased\w+|QueryThreadCycleTime|QueryProcessCycleTime|_Query_perf_\w+|_Xtime_get_ticks|_?time(64)?|clock(_gettime)?|gettimeofday|_?(localtime|gmtime|mktime|tzset)\w*|SDL_GetTicks\w*|SDL_GetPerformance\w+|"
                  r"SDL_GetCurrentTime|std::chrono::.*::now|__std_tzdb\w*|(System|File|Local)?TimeTo\w+|__wasi_clock_\w+|strftime|std::chrono::(_V2::)?(system|steady)_clock.*"),
    ("files", r"_?w?fopen(_s|64)?|_?wfsopen|freopen|fread|fwrite|fgetc|fputc|fgets|fputs|ungetc|fflush|fclose|fseek\w*|_fseeki64|ftell\w*|fsetpos|fgetpos|setvbuf|_(un)?lock_file|_get_stream_buffer_pointers|tmpfile|"
              r"(open|creat|fcntl|ioctl|dirfd|fdopen|fileno|umask|mkstemp|copy_file_range|sendfile|inotify_\w+|statvfs|chown|getcwd|chdir|read|write|pread|pwrite|close|stat|lstat|fstat|unlink|remove|rename|mkdir|rmdir|opendir|readdir|closedir|access|chmod|truncate|ftruncate|fsync|link|symlink|readlink|realpath|flock|lseek)(at|64|64_r|_r|dir)?|"
              r"__std_fs_(?!convert|code_page)\w+|std::_Fiopen|std::basic_[io]?f(ile|stream).*|(mkdtemp|mmap|munmap|setxattr|getxattr)|std::filesystem::(?!path\b).*|std::__fs::.*|GetSystem(Windows)?Directory\w*|GetWindowsDirectory\w*|SearchPath\w*|K32GetMappedFileName\w*|QueryDosDevice\w*|DeviceIoControl|SHGet(Known)?FolderPath\w*|GetTempPath\w*|"
              r"(Create|Open|Read|Write|Delete|Move|Copy|Replace|Lock|Unlock|Flush|Find\w*|Get|Set|Un?mapViewOf|MapViewOf)(First|Next|End)?(File|Directory|Disk|Volume|Drive|FullPath|LongPath|FinalPath|Change)\w*|"
              r"FindClose|Create(Hard|Symbolic)Link\w*|RemoveDirectory\w*|SDL_(IOFromFile|RWFromFile|LoadFile|SaveFile|GetBasePath|GetPrefPath|OpenIO|ReadIO|WriteIO|CloseIO)\w*|__wasi_(path|fd)_\w+"),
    ("the clipboard", r"\w*Clipboard\w*|SDL_\w*PrimarySelection\w*"),
    ("the mouse and the keyboard", r"(Get|Set|Clip|Show|Load)Cursor\w*|Get(Async)?Key(State|board\w*|NameText\w*)|(Un)?[Rr]egisterHotKey|SendInput|mouse_event|keybd_event|(Set|Release|Get)Capture|MapVirtualKey\w*|ToUnicode\w*|SDL_[GS]etModState|"
                                    r"SDL_\w*(Mouse|Keyboard|Cursor|Key|Scancode|TextInput|Gamepad|Joystick)\w*"),
    ("windows and the screen", r"SDL_\w*(Window|Display|Render|Texture|Surface|GL_|VideoDriver|MessageBox|Tray)\w*|(Create|Destroy|Show|Move|Set|Get|Find|Enum|Update|Invalidate|Is|Close|Flash|Animate|Bring|Begin|End|Redraw|Validate|Adjust|Child)\w*"
                                r"(Window|Rect|Paint|Dialog|Monitor|Layer|DC|Icon|Class|Menu|DlgItem|Focus|Parent|Ancestor|Zoomed|Iconic|Region|Caret)\w*|MonitorFrom\w+|ChangeWindowMessage\w*|DefWindowProc\w*|(Task)?Dialog\w*|MessageBox\w*|"
                                r"(Post|Send|Peek|Get|Translate|Dispatch|Register\w*)(Thread)?Message\w*|PostQuitMessage|RegisterClass\w*|IsIconic|IsZoomed|(Get|Set)System(Metrics|Menu)|Dwm\w+|Shell_NotifyIcon\w*|\w*WinEvent\w*|"
                                r"(Create|Open|Close|Switch|SetThread)Desktop\w*|SDL_(HasEvent|RunOnMainThread|SetX11EventHook)|(Delete|Release|Save|Restore)DC|GetDIBits|(Intersect|Select|Exclude)Clip\w+|Load(Icon|Image|Bitmap)\w*|(Unr|R)egisterClass\w*|CallWindowProc\w*|AllowSetForegroundWindow|WindowFrom\w+|PrintWindow|GetQueueStatus|EnumDisplay\w+|WTS\w+SessionNotification|SetProcessDpi\w+|GetSysColor\w*|SDL_(Init(SubSystem)?|WasInit|QuitSubSystem|PushEvent|(Add|Remove)EventWatch|SetEventFilter|SetAppMetadata)|(BitBlt|StretchBlt|DrawText\w*|TextOut\w*|FillRect|SelectObject|CreateFont\w*|CreateSolidBrush|DeleteObject|SetBkMode|SetTextColor|GetDeviceCaps|GetTextExtent\w*|CreateCompatible\w*)|X[A-Z][A-Za-z]+|wl_\w+|xcb_\w+"),
    ("sound", r"SDL_\w*Audio\w*|PlaySound\w*|MessageBeep|Beep|waveOut\w*|SDL_LoadWAV\w*"),
    ("chance", r"std::_Random_device|std::random_device.*|rand|srand|rand_s|random|BCryptGenRandom|RtlGenRandom|SystemFunction036|CryptGenRandom|getentropy|getrandom|arc4random\w*|SDL_rand\w*|__wasi_random_get|CoCreateGuid|UuidCreate"),
    ("the network", r"WSA\w+|socket|socketpair|connect|bind|listen|accept4?|send(to|msg)?|recv(from|msg)?|shutdown|closesocket|ioctlsocket|[gs]etsockopt|getsockname|getpeername|getaddrinfo\w*|freeaddrinfo|inet_\w+|InetN?[pn]to[pn]\w*|"
                    r"[nh]to[nh][sl]|WinHttp\w+|Internet\w+|HttpOpen\w*|URLDownload\w*|GetExtended(Tcp|Udp)Table|__WSAFDIsSet|DnsQuery\w*|__wasi_sock_\w+"),
    ("other programs", r"CreateProcess\w*|ShellExecute\w*|(Open|Terminate|GetExitCode|Query|NtQueryInformation|Enum)\w*Process\w*(?<!CurrentProcess)(?<!CurrentProcessId)|(Create|Assign|Set|Terminate|Query)\w*JobObject\w*|Process32\w+|CreateToolhelp32Snapshot|"
                       r"_?w?system|_?w?popen|_?w?pclose|v?fork|exec[lv]\w*|posix_spawn\w*|kill|killpg|waitid|sig(action|addset|altstack|emptyset|fillset|procmask|timedwait|nal|wait)|pidfd_\w+|prctl|setsid|(grant|unlock)pt|ptsname\w*|posix_openpt|waitpid|wait4?|(Create|Connect|Disconnect|Wait|Peek|Set|Get)Named?Pipe\w*|CreatePipe|pipe2?|CreatePseudoConsole|\w*PseudoConsole|forkpty|openpty|SDL_OpenURL|SDL_\w*Process\w*|CoCreateInstance\w*|(Open|Close|Query|Start|Control)Service\w*|OpenSCManager\w*|GetProcessTimes|IsProcessInJob|CreateRemoteThread\w*|WriteProcessMemory|ReadProcessMemory"),
    ("what is set on this PC", r"Reg(Open|Create|Query|Set|Delete|Close|Enum|Notify)\w*|SystemParametersInfo\w*|_?w?getenv(_s)?|_?w?dupenv_s|_?w?putenv\w*|setenv|unsetenv|(Get|Set|Free|Expand)Environment\w*|SDL_(Get|Set)Hint\w*|environ|SDL_setenv\w*|GetCommandLine\w*|__p___w?arg[cv]|(Create|Destroy)EnvironmentBlock"),
    ("whose account it is", r"GetUserName\w*|GetComputerName\w*|LookupAccount\w*|\w*(Token|Sid|Security|Acl|Ace)\w*(?<!Inside)|Impersonate\w*|RevertToSelf|get(e?[ug]id|pwuid|pwnam|login)(_r)?|CryptProtectData|CryptUnprotectData|Logon\w+|NetUser\w+|\w*AppContainer\w*"),
    ("code from other files", r"(Load|Free)Library\w*|SetDefaultDllDirectories|\w*ActCtx\w*|GetProcAddress|GetModule\w+|dl(open|sym|close|error|addr|info)|SDL_(Load|Unload)(Object|Function)|wasmtime_\w+|wasm_\w+|wasi_\w+"),
    ("waiting and threads", r"Sleep(Ex)?|_Thrd_\w+|_beginthread(ex)?|CreateThread|Get\w*Thread\w*|Set\w*Thread\w*|ResumeThread|WaitFor\w+|MsgWait\w+|(Create|Set|Reset|Open)(Event|Mutex|Semaphore|WaitableTimer)\w*|ReleaseMutex|CancelIo\w*|"
                                          r"GetOverlappedResult|_?(Mtx|Cnd|Smtx)_\w+|\w*SRWLock\w*|\w*ConditionVariable\w*|\w*CriticalSection\w*|pthread_\w+|sched_\w+|(Set|Kill)Timer|(Set|Cancel)WaitableTimer\w*|CancelSynchronousIo|nanosleep|usleep|sleep|poll|ppoll|select|epoll_\w+|eventfd\w*|alarm|pause|SDL_(Delay|WaitEvent|PollEvent|PumpEvents|"
                                          r"CreateThread|WaitThread)\w*|std::(thread|condition_variable|this_thread|mutex)\b.*|__std_atomic_\w+|__gthread\w+|std::__cv\w*.*|__wasi_poll_\w+|__wasi_sched_yield"),
    ("what is said on a console", r"_?v?f?w?printf\w*|puts|putchar|putc|perror|__stdio_common_vf?printf\w*|__acrt_iob_func|std::(cout|cerr|clog|cin|print\w*|vprint\w*)|_?isatty|tc[gs]et\w+|std(out|err|in)|(Read|Write|Set|Get|Alloc|Free|Attach)Console\w*|(Get|Set)StdHandle|"
                                   r"OutputDebugString\w*|SDL_Log\w*|std::__open_terminal|std::_Print_\w+|__std_get_unicode_console_\w+|__std_print\w*"),
    ("the end of the program", r"_?exit|_Exit|abort|quick_exit|ExitProcess|FatalExit|raise|SDL_Quit"),
]
#: What reaches nothing. In rows by what they are, as a name that stands here by mistake makes a false "nothing": what is in neither table is said to be unknown.
NOTHING = [
    # memory, letters and numbers, by the C library
    r"(mem|str|wcs|wmem|mbs|mbr|wcr)\w+", r"_?_?(malloc|calloc|realloc|free|_?aligned_\w+|_?msize\w*)", r"_?v?s[nw]?n?w?(printf|scanf)(_s)?", r"__stdio_common_v(s|ns)\w+", r"ato(i|l|ll|f)", r"__isoc(23|99)_\w+", r"__libc_single_threaded|__once_proxy|_ITM_\w+", r"(l|ll|imax)?(abs|div)", r"qsort(_s)?|bsearch",
    r"_?isw?(alnum|alpha|blank|cntrl|digit|graph|lower|print|punct|space|upper|xdigit|ctype|leadbyte)(_l)?", r"_?tow?(upper|lower)(_l)?|towctrans|wctype|wctrans", r"_?(errno|_errno_location|errno_location|_errno)|_dosmaperr", r"localeconv|setlocale|\w*locale_t?|(new|use|free|dup)locale|__locale\w+|nl_langinfo\w*",
    # arithmetic
    r"(a?(sin|cos|tan)h?|sincos|atan2|sqrt|cbrt|exp2?|expm1|log(2|10|1p|b)?|pow|floor|ceil|round|trunc|rint|nearbyint|l?l?round|l?l?rint|fmod|remainder|fma|fmax|fmin|fdim|fabs|hypot|ldexp|frexp|modf|scalb(l?n)|copysign|erfc?|[tl]gamma|nan|nextafter)[fl]?",
    r"_?(l|f)?d?(class|test|sign|pcomp|unscale|int)\w{0,4}|_?_(isnan|isinf|finite)\w*|_ldsign|_fdsign|_dsign|__(u?(div|mod|divmod)|mul|ash[lr]|lshr|fix\w*|float\w*|extend\w*|trunc\w*|add|sub)[a-z]{2}[0-9]\w*",
    # the compiler's own, and the C++ library's where it only counts
    r"operator.*", r"__(security|GS|guard|chkstk|isa|tls|dyn_tls|RT|C_specific|CxxFrameHandler|Cxx|ImageBase|ExceptionPtr|uncaught|current_exception|processing|DestructException|scrt|acrt_initialize|vcrt|report|local_unwind|SEH|stack_chk|dso_handle|gxx_personality|TMC|cxa|cpu|emutls)\w*|_chkstk",
    r"__std_(find|min|max|minmax|swap|count|reverse|rotate|exception|terminate|type_info|mismatch|search|remove|replace|regex|bitset|init_once|system_error|syserror|is_|has_|adjacent|execution|unique|includes|format)\w*", r"\w+_chk", r"_(Init_thread_\w+|tls_\w+|Unwind_\w+|CxxThrow\w*|purecall|fltused|Avx\w+)",
    r"_(Towlower|Towupper|Getcoll|Getwctypes?)|_wcsn?icmp|_strn?icmp|__std_(calloc|free)_crt|__std_fs_(convert\w*|code_page)|__tlregdtor|__type_info_root_node|eh vector .*|GCC_except_table\d*|__dynamic_cast|__(un)?ord[a-z]f2|__(eq|ne|lt|gt|le|ge)[a-z]f2|std::filesystem::path\b.*", r"_X(bad|length|out|overflow|runtime|invalid|regex)\w*", r"_(Tolower|Toupper|Getctype|Getcvt|Getdays|Getmonths|Getdateorder|Gettnames|W_Get\w+|Strcoll|Strxfrm|Wcscoll|Wcsxfrm|Mbrtowc|Wcrtomb|Sto\w+|Strftime|Wcsftime|Strerror|Syserror\w*|Winerror\w*|Execute_once|__std\w*)",
    r"_invalid_parameter\w*|terminate|unexpected|_?_?(set|long)jmp\w*|getpid|getppid|sysconf|dl_iterate_phdr|_dl_find_object|program_invocation\w*|sigabbrev_np|atexit|_onexit|at_quick_exit|__assert\w*|_wassert|std", r"typeinfo .*|vtable for .*|VTT for .*|guard variable .*|construction vtable .*|.*`.*'|DW\.ref\..*|_GLOBAL_OFFSET_TABLE_|__wasm_\w+|__(stack_pointer|memory_base|table_base|indirect_function_table|heap_base)",
    r"std::(?!_Random|random_device|_Fiopen|filesystem|__fs|basic_[io]?f(ile|stream)|thread|this_thread|condition_|mutex|__cv|chrono|cout|cerr|clog|cin|print|vprint|_Print|__open_terminal).*",
    # Windows' and SDL's, where they only count, or hold and let go what somebody else opened
    r"(Get|Set)LastError|(Multi|Wide)\w+To\w+(Byte|Char)|FormatMessage\w*|Local(Alloc|Free)|Global(Alloc|Free|Lock|Unlock|Size)|Heap\w+|GetProcessHeap|Virtual(Alloc|Free|Protect|Query)|CloseHandle|DuplicateHandle|(Get|Set|Compare)(Handle|Object)(Information|Handles)?|GetCurrent(Process|Thread)(Id)?",
    r"(En|De)code(System)?Pointer|IsDebuggerPresent|CoTaskMem\w+|Co(Uni|I)nitialize\w*|Char(Upper|Lower)\w*|CompareString\w*|LCMapString\w*|Ver(SetConditionMask|ifyVersionInfo\w*)|(Initialize|Update|Delete)ProcThreadAttribute\w*|(Equal|Intersect|Union|Set|Copy|Offset|Inflate|IsEmpty|PtIn|Subtract)Rect\w*",
    r"(MulDiv|GetACP|GetOEMCP|FoldString\w*|IsBadReadPtr|IsProcessorFeaturePresent|Rtl(CaptureContext|LookupFunctionEntry|VirtualUnwind)|SetUnhandledExceptionFilter|NetApiBufferFree|CommandLineToArgv\w*|BCrypt(Hash|OpenAlgorithm\w*|CloseAlgorithm\w*|\w*Hash\w*)|_?(CLSID|IID|GUID)_\w+)",
    r"SDL_\w*Propert\w*", r"SDL_(free|malloc|calloc|realloc|mem\w+|str\w+|snprintf|GetError|ClearError|SetError|qsort|(Get|Has)Rect\w+|PointInRect\w*)"]
_THESE = [(kind, re.compile(words)) for kind, words in KINDS]
_NOTHING = re.compile("|".join("(?:%s)" % row for row in NOTHING))


def kind(name):
    bare = name.removeprefix("__imp_").lstrip("@").split("@")[0]
    if bare in ("_Init_thread_header", "_Init_thread_footer"):
        return ""
    for word, those in _THESE:
        if those.fullmatch(bare):
            return word
    return "" if _NOTHING.fullmatch(bare) else None


def readable(name):
    """As a person knows it."""
    return name.removeprefix("__imp_").split("<")[0] if name.startswith("std::") else name.removeprefix("__imp_")
