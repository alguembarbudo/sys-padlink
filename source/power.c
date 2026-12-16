#include <string.h>
#include <switch.h>
#include "power.h"
#include "protocol.h"

/* Private PSC module ID reserved for Sys-PadLink. */
#define PADLINK_PSC_MODULE_ID ((PscPmModuleId)0x5044)

static PscPmModule power_module;
static bool pscm_initialized;
static bool psc_registered;
static bool power_ready;
static bool suspended;
static bool resume_requested;

bool power_init(void)
{
	static const u32 dependencies[] = { PscPmModuleId_Fs };
	Result rc;

	rc = pscmInitialize();
	if (R_FAILED(rc))
		return (false);
	pscm_initialized = true;

	rc = pscmGetPmModule(&power_module, PADLINK_PSC_MODULE_ID,
		dependencies, sizeof(dependencies) / sizeof(dependencies[0]), true);
	if (R_FAILED(rc))
	{
		pscmExit();
		pscm_initialized = false;
		return (false);
	}

	psc_registered = true;
	power_ready = true;
	return (true);
}

bool power_is_ready(void)
{
	return (power_ready && psc_registered);
}

void power_process_event(void)
{
	PscPmState state;
	u32 flags = 0;
	Result rc;

	if (!psc_registered)
		return ;

	/* While asleep, block only on the PSC event, never on UDP. */
	rc = eventWait(&power_module.event, suspended ? ~0ULL : 0);
	if (R_FAILED(rc))
		return ;
	if (R_FAILED(pscPmModuleGetRequest(&power_module, &state, &flags)))
		return ;

	switch (state)
	{
		case PscPmState_ReadySleep:
		case PscPmState_ReadyShutdown:
			if (!suspended)
			{
				/* Do not touch sockets or SD during the sleep transition. */
				if (virtual_device_ready)
				{
					hiddbgDetachHdlsVirtualDevice(controller_handle);
					virtual_device_ready = false;
					memset(&controller_handle, 0, sizeof(controller_handle));
				}
				suspended = true;
			}
			break ;
		case PscPmState_ReadyAwaken:
			if (suspended)
			{
				suspended = false;
				resume_requested = true;
			}
			break ;
		default:
			/* No Hiddbg or network operations for unrelated PSC events. */
			break ;
	}

	(void)flags;
	pscPmModuleAcknowledge(&power_module, state);
}

bool power_take_resume_request(void)
{
	bool pending = resume_requested;

	resume_requested = false;
	return (pending);
}

void power_drop_socket(void)
{
	if (socket_fd >= 0)
		close(socket_fd);
	socket_fd = -1;
}

void power_prepare_resume(void)
{
	/* The pre-sleep BSD descriptor is stale after the WLAN stack resumes. */
	power_drop_socket();
}

void power_try_recover(void)
{
	int new_socket;

	/* Reopen only the UDP listener. The virtual controller is attached by
	 * apply_device_state() when the first valid input packet arrives. */
	if (socket_fd >= 0)
		return ;

	memset(&servaddr, 0, sizeof(servaddr));
	servaddr.sin_family = AF_INET;
	servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
	servaddr.sin_port = htons(PORT);

	new_socket = socket(AF_INET, SOCK_DGRAM, 0);
	if (new_socket < 0)
		return ;

	if (bind(new_socket, (struct sockaddr *)&servaddr, sizeof(servaddr)) == 0)
		socket_fd = new_socket;
	else
		close(new_socket);
}

void power_exit(void)
{
	if (psc_registered)
	{
		pscPmModuleFinalize(&power_module);
		pscPmModuleClose(&power_module);
		psc_registered = false;
	}
	if (pscm_initialized)
	{
		pscmExit();
		pscm_initialized = false;
	}
	power_ready = false;
}
