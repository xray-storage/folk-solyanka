#pragma once
#include <string>   

enum CO_SYS_INFO_STATUS
{
	CO_INIT_ERROR,
	CO_INIT_SECURITY_ERROR,
	CO_CREATE_INSTANCE_ERROR,
	CO_CONNECT_SERVER_ERROR,
	CO_SET_PRIVILEGE_ERROR,
	CO_EXECUTE_QUERY_ERROR,
	CO_GET_PARAMETER_ERROR,
	CO_SUCCESS,
};

struct HWID_INFO
{
	std::string UUID;
	std::string motherboard_serial;
	std::string drive_serial;
	std::string bios_serial;
	std::string processor_id;

	[[nodiscard]] bool operator==(const HWID_INFO&) const;
	[[nodiscard]] bool operator!=(const HWID_INFO&) const;
};

std::string CO_SYS_INFO_STATUS_to_string(void*) noexcept;

void* __builtin_hwcheck(CO_SYS_INFO_STATUS*);
void* __builtin_hwformat(const char*, const char*);
void __builtin_hwfree(void**);
bool __builtin_hwcmp(void*, void*);