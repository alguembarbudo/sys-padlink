#ifndef PROTOCOL_H
# define PROTOCOL_H

//----------------------------------------------------------------------------//
//                      defines                      //
//----------------------------------------------------------------------------//

# define PORT			6000
# define MAGIC_NUMBER	0x3276
#define PADLINK_PROTOCOL_V2 2
#define PADLINK_V2_ACK_TYPE 0xA1
#define PADLINK_V2_OK 0
#define PADLINK_V2_STALE 1
#define PADLINK_V2_ERROR 2


//----------------------------------------------------------------------------//
//                      includes                     //
//----------------------------------------------------------------------------//

#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <switch.h>

//----------------------------------------------------------------------------//
//                     variables                     //
//----------------------------------------------------------------------------//

// work memory
extern u8								*workmem;
extern size_t							workmem_size;
extern bool hiddbg_initialized;
extern bool work_buffer_attached;
extern bool virtual_device_ready;
extern bool socket_service_initialized;
extern Result hiddbg_setup_result;

// controller session and handle
extern HiddbgHdlsSessionId				session_id;
extern HiddbgHdlsHandle					controller_handle;

// controller type and state
extern HidDeviceType					controller_initialized_type;
extern HiddbgHdlsState					controller_state;

// controller device information
extern HiddbgHdlsDeviceInfo				controller_device;

// socket
extern int								socket_fd;
extern struct sockaddr_in				servaddr;
extern struct sockaddr_in				cliaddr;

//----------------------------------------------------------------------------//
//                       enums                       //
//----------------------------------------------------------------------------//

enum e_packet_type
{
	HAS_BUTTONS			= BIT(0),
	HAS_RIGHT_ANALOG	= BIT(1),
	HAS_LEFT_ANALOG		= BIT(2),
	// HAS_GYROSCOPE		= BIT(3),		// Talvez
	// HAS_ACCELEROMETER	= BIT(4),
};

//----------------------------------------------------------------------------//
//                      typedefs                     //
//----------------------------------------------------------------------------//

typedef struct payload	payload;
typedef struct packet	packet;
typedef struct packet_v2 packet_v2;
typedef struct packet_v2_ack packet_v2_ack;


//----------------------------------------------------------------------------//
//                      structs                      //
//----------------------------------------------------------------------------//

struct __attribute__((__packed__)) payload
{
	u32	keys;
	s32	analog_right_x;
	s32	analog_right_y;
	s32	analog_left_x;
	s32	analog_left_y;
};

struct __attribute__((__packed__)) packet
{
	u16		magic_number;
	u16		packet_size;
	u8		packet_type;
	payload	payload;
};
struct __attribute__((__packed__)) packet_v2
{
    u16 magic_number;
    u16 packet_size;
    u8 version;
    u8 packet_type;
    u16 sequence;
    payload payload;
};

struct __attribute__((__packed__)) packet_v2_ack
{
    u16 magic_number;
    u8 version;
    u8 message_type;
    u16 sequence;
    u16 result;
};
 
/* Wire-format guards: V2 packet must be 28 bytes and ACK 8 bytes. */
typedef char padlink_packet_v2_size_check[
    sizeof(packet_v2) == 28 ? 1 : -1];
typedef char padlink_packet_v2_ack_size_check[
    sizeof(packet_v2_ack) == 8 ? 1 : -1];



//----------------------------------------------------------------------------//
//                     functions                     //
//----------------------------------------------------------------------------//

Result	init_all(void);
void	finalize(void);
Result	attach_virtual_controller(void);
Result	release_virtual_controller(void);
Result	apply_device_state(int packet_size, packet new_device_state);
Result apply_device_state_v2(int packet_size, packet_v2 new_device_state);

#endif
