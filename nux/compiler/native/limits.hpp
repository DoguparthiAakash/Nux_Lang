// Limits apply to the child executable, never to the compiler.
struct RunLimits {
  DWORD memory = 64, processes = 1, timeout = 5000;
  bool enabled = false;
  void parse(int &argc, wchar_t **argv, bool run) {
    std::set<std::wstring> seen;
    int keep = 3;
    for (int i = 3; i < argc; ++i) {
      std::wstring key = argv[i];
      DWORD *dest = key == L"--memory-mib"   ? &memory
                    : key == L"--processes"  ? &processes
                    : key == L"--timeout-ms" ? &timeout
                                             : nullptr;
      if (!dest && key != L"--limited") {
        argv[keep++] = argv[i];
        continue;
      }
      if (!run || !seen.insert(key).second)
        throw std::runtime_error(
            "limits require run source.nux and unique flags");
      enabled = true;
      if (!dest)
        continue;
      if (++i >= argc)
        throw std::runtime_error("missing limit value");
      std::wstring value = argv[i];
      if (value.empty() || value.size() > 9 ||
          value.find_first_not_of(L"0123456789") != std::wstring::npos)
        throw std::runtime_error("expected positive integer limit");
      *dest = std::stoul(value);
      if (!*dest)
        throw std::runtime_error("zero limit is invalid");
    }
    if (argc >= 3)
      argc = keep;
  }
  int execute(const fs::path &exe) {
    struct Handle {
      HANDLE h;
      ~Handle() {
        if (h)
          CloseHandle(h);
      }
    };
    Handle job{CreateJobObjectW(nullptr, nullptr)};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_JOB_MEMORY | JOB_OBJECT_LIMIT_ACTIVE_PROCESS |
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    limits.BasicLimitInformation.ActiveProcessLimit = processes;
    limits.JobMemoryLimit = SIZE_T(memory) * 1024 * 1024;
    if (!job.h ||
        !SetInformationJobObject(job.h, JobObjectExtendedLimitInformation,
                                 &limits, sizeof limits))
      throw std::runtime_error("cannot configure Windows job limits");
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, TRUE,
                        CREATE_SUSPENDED, nullptr, nullptr, &si, &pi))
      throw std::runtime_error("cannot launch limited program");
    Handle process{pi.hProcess}, thread{pi.hThread};
    if (!AssignProcessToJobObject(job.h, process.h) ||
        ResumeThread(thread.h) == DWORD(-1)) {
      TerminateProcess(process.h, 1);
      WaitForSingleObject(process.h, INFINITE);
      throw std::runtime_error("cannot enforce limits; program not started");
    }
    DWORD state = WaitForSingleObject(process.h, timeout);
    if (state == WAIT_TIMEOUT) {
      if (!TerminateJobObject(job.h, 124))
        throw std::runtime_error("cannot terminate job");
      WaitForSingleObject(process.h, INFINITE);
      std::cerr << "nux: time limit exceeded\n";
      return 124;
    }
    DWORD status;
    if (state != WAIT_OBJECT_0 || !GetExitCodeProcess(process.h, &status))
      throw std::runtime_error("failed to monitor job");
    if (QueryInformationJobObject(job.h, JobObjectExtendedLimitInformation,
                                  &limits, sizeof limits, nullptr))
      std::cerr << "nux: peak job commit " << limits.PeakJobMemoryUsed
                << " bytes\n";
    return static_cast<int>(status);
  }
};
