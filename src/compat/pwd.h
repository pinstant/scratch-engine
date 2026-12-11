// pwd.h - no user accounts on Pinstant: getpwuid() finds nobody.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
struct passwd { char *pw_name; char *pw_dir; };
static inline unsigned getuid(void) { return 0; }
static inline struct passwd *getpwuid(unsigned uid) { (void)uid; return 0; }
#ifdef __cplusplus
}
#endif
