#pragma once

void HTTP_Initialize();
int HTTP_Get(const char* hostname, const char* path);
void HTTP_Process();
int HTTP_IsBusy();
