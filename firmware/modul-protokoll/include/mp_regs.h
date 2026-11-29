/*
 * Modul-protokoll – regisztercímek (16 bites címtartomány, értékek legfeljebb 4 bájtosak).
 *
 *   0x0000–0x00FF  közös: azonosítás, állapot, mérések (minden modulon)
 *   0x1000–0x1FFF  LED-modul
 *   0x2000–0x2FFF  relémodul
 *   0x3000–0x3FFF  bemeneti modul
 *
 * Az „L” jelűeket maga a könyvtár (mp_node.c) kezeli; a többit a modul firmware-e adja a saját
 * regisztertáblájában (mp_reg_t). Hozzáférés: R = olvasható, W = írható, W1C = írással a megadott bitek törlődnek.
 */
#ifndef MP_REGS_H
#define MP_REGS_H

/* ---- közös: azonosítás (L) ---- */
#define MP_REG_PROTO_VERSION 0x0000 /* u8  R  L */
#define MP_REG_HW_TYPE 0x0001       /* u8  R  L  HW-ID sáv: 1 LED, 2 relé (24 V), 3 bemeneti, 4 relé (12 V), 15 firmware-ből */
#define MP_REG_HW_REV 0x0002        /* u8  R  L */
#define MP_REG_FW_VERSION 0x0003    /* u16 R  L  major << 8 | minor */
#define MP_REG_UID0 0x0004          /* u32 R  L  UID 0–3. bájt */
#define MP_REG_UID1 0x0005          /* u32 R  L  UID 4–7. bájt */
#define MP_REG_UID2 0x0006          /* u32 R  L  UID 8–11. bájt */
#define MP_REG_UID32 0x0007         /* u32 R  L  CRC-32 a UID-ra (a címkiosztás kulcsa) */
#define MP_REG_NODE_ID 0x0008       /* u8  R  L */

/* ---- közös: állapot ---- */
#define MP_REG_ERROR_FLAGS 0x0010 /* u32 R/W1C L  hibabitek (MP_ERR_*) */
#define MP_REG_HB_PERIOD 0x0011   /* u16 RW  L  heartbeat-periódus ms-ban (100–10000) */
#define MP_REG_UPTIME 0x0012      /* u32 R      másodperc */

/* ---- közös: mérések (a modul firmware-e adja) ---- */
#define MP_REG_VBUS_MV 0x0020  /* u16 R  a modulhoz jutó V_BUS (PC1) */
#define MP_REG_VIN_MV 0x0021   /* u16 R  a 12–26 V-os terhelési táp (PB1; LED és relé) */
#define MP_REG_TEMP 0x0022     /* i16 R  NYÁK-hőmérséklet, 0,1 °C (MCP9701A) */
#define MP_REG_MCU_TEMP 0x0023 /* i16 R  MCU belső hőmérője, 0,1 °C */
#define MP_REG_CAN_ERRORS 0x0030 /* u16 R  TEC << 8 | REC */
#define MP_REG_CAN_BUSOFF 0x0031 /* u16 R  bus-off események száma */

/* ---- közös hibabitek (MP_REG_ERROR_FLAGS, heartbeat, EMCY) ---- */
#define MP_ERR_VBUS_LOW (1u << 0)
#define MP_ERR_VIN_LOW (1u << 1)      /* a terhelési táp hiányzik vagy kevés */
#define MP_ERR_OVERTEMP (1u << 2)
#define MP_ERR_OVERCURRENT (1u << 3)  /* hardveres lekapcsolás (break) történt */
#define MP_ERR_FUSE (1u << 4)         /* kiégett biztosíték */
#define MP_ERR_CAN (1u << 5)          /* error passive / bus-off volt */
#define MP_ERR_HW_ID (1u << 6)        /* érvénytelen HW-ID */
#define MP_ERR_SELFTEST (1u << 7)     /* önteszt hiba (D125) */
/* 16–31: modultípusonként */

/* ---- EMCY-kódok (az EMCY-keret első két bájtja) ---- */
#define MP_EMCY_NONE 0x0000 /* minden hiba megszűnt */
#define MP_EMCY_OVERCURRENT 0x2300
#define MP_EMCY_VOLTAGE 0x3100
#define MP_EMCY_OVERTEMP 0x4200
#define MP_EMCY_FUSE 0x5000
#define MP_EMCY_COMM 0x8100

#endif /* MP_REGS_H */
