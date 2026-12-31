#pragma once

#include <cstdint>
#include <string>

void HostNvsReset();
void HostNvsSetPartitionPresent(bool present);
void HostNvsSetInitFails(bool fails);
void HostNvsSetStrFailBudget(int remaining_failures);
void HostNvsSetStrFailOnCall(int call_number);
void HostNvsSetCommitFails(bool fails);
void HostNvsSetOpenFails(bool fails);
void HostNvsSetWriteFails(bool fails);
void HostFlashSetWriteFails(bool fails);
void HostNvsEraseDefault();
void HostFlashSetCal(const uint32_t* data, size_t count);
void HostFlashClearCal();
bool HostNvsHas(const char* partition, const char* ns, const char* key);
std::string HostNvsGetStr(const char* partition, const char* ns, const char* key);
void HostNvsPutStr(const char* partition, const char* ns, const char* key, const std::string& value);
void HostNvsPutBlob(const char* partition, const char* ns, const char* key, const std::string& value);
std::string HostNvsGetBlob(const char* partition, const char* ns, const char* key);
bool HostNvsMigrated();
