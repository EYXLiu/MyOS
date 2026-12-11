#pragma once

void Shell_Initialize();
void Shell_KeyboardInput(char c);
void Shell_Execute(const char* command);

void Shell_NetworkUpdate();
int Shell_IsBusy();
void Shell_Update();
