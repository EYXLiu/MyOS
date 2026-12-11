#pragma once

#include <stdint.h>

void Shell_Help(void);
void Shell_Froggo(void);
void Shell_Clear(void);
void Shell_LS(void);
void Shell_PWD(void);
void Shell_CD(const char* path);
void Shell_Mkdir(const char* name);
void Shell_Mkfile(const char* name);
void Shell_Rmdir(const char* name);
void Shell_Rmfile(const char* name);
void Shell_Echo(int argc, char** argv);
void Shell_Cat(int argc, char** argv);
void Shell_Time();
void Shell_Ping(const char* address);
void Shell_DNS(const char* address);
void Shell_Test(const char* test_id);
