/* Two small DLLs for the Run as administrator test (built by tests\run.ps1 into tests\out\dlls): l2hd_dep.dll, and
 * with NEEDS_DEP l2hd_needs_dep.dll, which needs l2hd_dep.dll from its own folder, as Steam's steamclient.dll needs
 * tier0_s.dll and vstdlib_s.dll from Steam's folder. */
#ifdef NEEDS_DEP
__declspec(dllimport) int l2hd_dep(void);
__declspec(dllexport) int l2hd_needs_dep(void) { return l2hd_dep() + 1; }
#else
__declspec(dllexport) int l2hd_dep(void) { return 1; }
#endif
