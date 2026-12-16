#![no_std]

//! Wire protocol shared by the Nintendo 3DS client and Switch receiver.

pub const PORT: u16 = 6000;
pub const CLIENT_PORT: u16 = 6001;
pub const MAGIC: u16 = 0x3276;
pub const PACKET_SIZE: usize = 25;

pub const HAS_BUTTONS: u8 = 1 << 0;
pub const HAS_RIGHT_ANALOG: u8 = 1 << 1;
pub const HAS_LEFT_ANALOG: u8 = 1 << 2;

pub const DISCOVERY_REQUEST: &[u8] = b"3DSWITCH_DISCOVER_V1";
pub const DISCOVERY_RESPONSE: &[u8] = b"3DSWITCH_READY_V1";
pub const DISCOVERY_ACK: &[u8] = b"3DSWITCH_ACK_V1";

// libctru key bit positions.
const KEY_A: u32 = 1 << 0;
const KEY_B: u32 = 1 << 1;
pub const KEY_SELECT: u32 = 1 << 2;
pub const KEY_START: u32 = 1 << 3;
const KEY_RIGHT: u32 = 1 << 4;
const KEY_LEFT: u32 = 1 << 5;
const KEY_UP: u32 = 1 << 6;
const KEY_DOWN: u32 = 1 << 7;
const KEY_R: u32 = 1 << 8;
const KEY_L: u32 = 1 << 9;
const KEY_X: u32 = 1 << 10;
const KEY_Y: u32 = 1 << 11;

// Nintendo Switch Pro Controller button positions.
const SW_A: u32 = 1 << 0;
const SW_B: u32 = 1 << 1;
const SW_X: u32 = 1 << 2;
const SW_Y: u32 = 1 << 3;
const SW_ZL: u32 = 1 << 8;
const SW_ZR: u32 = 1 << 9;
const SW_PLUS: u32 = 1 << 10;
const SW_MINUS: u32 = 1 << 11;
const SW_LEFT: u32 = 1 << 12;
const SW_UP: u32 = 1 << 13;
const SW_RIGHT: u32 = 1 << 14;
const SW_DOWN: u32 = 1 << 15;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct InputPacket {
    pub packet_type: u8,
    pub buttons: u32,
    pub right_x: i32,
    pub right_y: i32,
    pub left_x: i32,
    pub left_y: i32,
}

impl InputPacket {
    pub fn from_3ds_input(keys: u32, circle_pad: (i16, i16)) -> Self {
        let mut buttons = 0;

        if keys & KEY_A != 0 { buttons |= SW_A; }
        if keys & KEY_B != 0 { buttons |= SW_B; }
        if keys & KEY_X != 0 { buttons |= SW_X; }
        if keys & KEY_Y != 0 { buttons |= SW_Y; }
        if keys & KEY_SELECT != 0 { buttons |= SW_MINUS; }
        if keys & KEY_START != 0 { buttons |= SW_PLUS; }
        if keys & KEY_RIGHT != 0 { buttons |= SW_RIGHT; }
        if keys & KEY_LEFT != 0 { buttons |= SW_LEFT; }
        if keys & KEY_UP != 0 { buttons |= SW_UP; }
        if keys & KEY_DOWN != 0 { buttons |= SW_DOWN; }
        if keys & KEY_R != 0 { buttons |= SW_ZR; }
        if keys & KEY_L != 0 { buttons |= SW_ZL; }

        Self {
            packet_type: HAS_BUTTONS | HAS_LEFT_ANALOG,
            buttons,
            right_x: 0,
            right_y: 0,
            left_x: map_axis(circle_pad.0),
            left_y: map_axis(circle_pad.1),
        }
    }

    pub fn encode(self) -> [u8; PACKET_SIZE] {
        let mut out = [0u8; PACKET_SIZE];
        out[0..2].copy_from_slice(&MAGIC.to_le_bytes());
        out[2..4].copy_from_slice(&(PACKET_SIZE as u16).to_le_bytes());
        out[4] = self.packet_type;
        out[5..9].copy_from_slice(&self.buttons.to_le_bytes());
        out[9..13].copy_from_slice(&self.right_x.to_le_bytes());
        out[13..17].copy_from_slice(&self.right_y.to_le_bytes());
        out[17..21].copy_from_slice(&self.left_x.to_le_bytes());
        out[21..25].copy_from_slice(&self.left_y.to_le_bytes());
        out
    }

    pub fn decode(raw: &[u8]) -> Option<Self> {
        if raw.len() != PACKET_SIZE {
            return None;
        }

        let magic = u16::from_le_bytes([raw[0], raw[1]]);
        let size = u16::from_le_bytes([raw[2], raw[3]]);
        if magic != MAGIC || size as usize != PACKET_SIZE {
            return None;
        }

        Some(Self {
            packet_type: raw[4],
            buttons: u32::from_le_bytes(raw[5..9].try_into().ok()?),
            right_x: i32::from_le_bytes(raw[9..13].try_into().ok()?),
            right_y: i32::from_le_bytes(raw[13..17].try_into().ok()?),
            left_x: i32::from_le_bytes(raw[17..21].try_into().ok()?),
            left_y: i32::from_le_bytes(raw[21..25].try_into().ok()?),
        })
    }
}

fn map_axis(value: i16) -> i32 {
    let clamped = (value as i32).clamp(-156, 156);
    clamped * 32_767 / 156
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn packet_round_trip_uses_25_byte_layout() {
        let packet = InputPacket {
            packet_type: HAS_BUTTONS | HAS_LEFT_ANALOG,
            buttons: 0x1234_5678,
            right_x: 0,
            right_y: 0,
            left_x: -32_767,
            left_y: 16_383,
        };
        let bytes = packet.encode();

        assert_eq!(bytes.len(), 25);
        assert_eq!(InputPacket::decode(&bytes), Some(packet));
    }

    #[test]
    fn packet_rejects_wrong_magic_and_size() {
        let mut bytes = InputPacket::default().encode();
        bytes[0] = 0;
        assert_eq!(InputPacket::decode(&bytes), None);

        let mut bytes = InputPacket::default().encode();
        bytes[2] = 24;
        assert_eq!(InputPacket::decode(&bytes), None);
    }

    #[test]
    fn circle_pad_is_clamped_and_scaled() {
        assert_eq!(map_axis(-200), -32_767);
        assert_eq!(map_axis(0), 0);
        assert_eq!(map_axis(156), 32_767);
    }
}
