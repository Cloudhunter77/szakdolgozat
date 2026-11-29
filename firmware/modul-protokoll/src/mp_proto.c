/* Modul-protokoll – keretkódolás (lásd mp_proto.h) */
#include "mp_proto.h"

#include <string.h>

uint32_t mp_crc32(const void *data, size_t len)
{
    /* CRC-32 (IEEE 802.3, reflektált, 0xEDB88320) – bitenként, tábla nélkül: kicsi, és csak induláskor kell */
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    while (len--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

static void frame_init(mp_frame_t *f, uint32_t id, uint8_t ext, uint8_t len)
{
    memset(f, 0, sizeof(*f));
    f->id = id;
    f->ext = ext;
    f->len = len;
}

void mp_make_nmt(mp_frame_t *f, uint8_t cmd, uint8_t node, uint8_t arg)
{
    frame_init(f, MP_ID(MP_FUNC_NMT, 0), 0, cmd == MP_NMT_IDENTIFY ? 3 : 2);
    f->data[0] = cmd;
    f->data[1] = node;
    f->data[2] = arg;
}

void mp_make_hb(mp_frame_t *f, uint8_t node, uint8_t state, uint32_t err_flags)
{
    frame_init(f, MP_ID(MP_FUNC_HB, node), 0, 5);
    f->data[0] = state;
    mp_put_u32(&f->data[1], err_flags);
}

void mp_make_hello(mp_frame_t *f, const mp_hello_t *h)
{
    frame_init(f, h->uid32 & MP_EXT_HASH_MASK, 1, 8);
    f->data[0] = (uint8_t)((h->hw_type & 0x0Fu) | ((h->proto & 0x07u) << 4) | (h->bootloader ? 0x80u : 0u));
    f->data[1] = h->hw_rev;
    f->data[2] = h->fw_major;
    f->data[3] = h->fw_minor;
    mp_put_u32(&f->data[4], h->uid32);
}

void mp_make_assign(mp_frame_t *f, uint32_t uid32, uint8_t node)
{
    frame_init(f, MP_EXT_ASSIGN_BIT | (uid32 & MP_EXT_HASH_MASK), 1, 5);
    f->data[0] = node;
    mp_put_u32(&f->data[1], uid32);
}

void mp_make_sdo(mp_frame_t *f, uint8_t func, uint8_t node, uint8_t op, uint16_t addr, uint8_t size_or_err,
                 uint32_t value)
{
    frame_init(f, MP_ID(func, node), 0, 8);
    f->data[0] = op;
    mp_put_u16(&f->data[1], addr);
    f->data[3] = size_or_err;
    mp_put_u32(&f->data[4], value);
}

void mp_make_emcy(mp_frame_t *f, uint8_t node, uint16_t code, uint32_t err_flags)
{
    frame_init(f, MP_ID(MP_FUNC_EMCY, node), 0, 6);
    mp_put_u16(&f->data[0], code);
    mp_put_u32(&f->data[2], err_flags);
}

bool mp_make_pdo(mp_frame_t *f, uint8_t func, uint8_t node, const uint8_t *data, uint8_t len)
{
    if (len > 8) {
        return false;
    }
    if (func != MP_FUNC_TPDO1 && func != MP_FUNC_TPDO2 && func != MP_FUNC_RPDO1 && func != MP_FUNC_RPDO2) {
        return false;
    }
    frame_init(f, MP_ID(func, node), 0, len);
    if (len) {
        memcpy(f->data, data, len);
    }
    return true;
}

bool mp_parse_hello(const mp_frame_t *f, mp_hello_t *h)
{
    if (!f->ext || (f->id & MP_EXT_ASSIGN_BIT) || f->len != 8) {
        return false;
    }
    h->uid32 = mp_get_u32(&f->data[4]);
    if ((h->uid32 & MP_EXT_HASH_MASK) != (f->id & MP_EXT_HASH_MASK)) {
        return false;
    }
    h->hw_type = f->data[0] & 0x0Fu;
    h->proto = (f->data[0] >> 4) & 0x07u;
    h->bootloader = (f->data[0] & 0x80u) != 0;
    h->hw_rev = f->data[1];
    h->fw_major = f->data[2];
    h->fw_minor = f->data[3];
    return true;
}

bool mp_parse_assign(const mp_frame_t *f, uint32_t *uid32, uint8_t *node)
{
    if (!f->ext || !(f->id & MP_EXT_ASSIGN_BIT) || f->len != 5) {
        return false;
    }
    *uid32 = mp_get_u32(&f->data[1]);
    *node = f->data[0];
    return (*uid32 & MP_EXT_HASH_MASK) == (f->id & MP_EXT_HASH_MASK);
}
