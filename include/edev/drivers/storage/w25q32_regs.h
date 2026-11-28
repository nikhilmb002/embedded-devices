#ifndef EDEV_W25Q32_REGS_H
#define EDEV_W25Q32_REGS_H

#include <stdint.h>

/* ---- Commands ---- */
#define W25Q32_CMD_WRITE_ENABLE          0x06
#define W25Q32_CMD_VOLATILE_SR_WRITE_EN  0x50
#define W25Q32_CMD_WRITE_DISABLE         0x04

#define W25Q32_CMD_READ_SR1              0x05
#define W25Q32_CMD_READ_SR2              0x35
#define W25Q32_CMD_READ_SR3              0x15
#define W25Q32_CMD_WRITE_SR1             0x01
#define W25Q32_CMD_WRITE_SR2             0x31
#define W25Q32_CMD_WRITE_SR3             0x11

#define W25Q32_CMD_READ                  0x03
#define W25Q32_CMD_FAST_READ             0x0B
#define W25Q32_CMD_PAGE_PROGRAM          0x02

#define W25Q32_CMD_SECTOR_ERASE_4K       0x20
#define W25Q32_CMD_BLOCK_ERASE_32K       0x52
#define W25Q32_CMD_BLOCK_ERASE_64K       0xD8
#define W25Q32_CMD_CHIP_ERASE_1          0xC7
#define W25Q32_CMD_CHIP_ERASE_2          0x60

#define W25Q32_CMD_ERASE_PROGRAM_SUSPEND 0x75
#define W25Q32_CMD_ERASE_PROGRAM_RESUME  0x7A

#define W25Q32_CMD_POWER_DOWN            0xB9
#define W25Q32_CMD_RELEASE_POWER_DOWN    0xAB

#define W25Q32_CMD_MFG_DEVICE_ID         0x90
#define W25Q32_CMD_JEDEC_ID              0x9F
#define W25Q32_CMD_UNIQUE_ID             0x4B
#define W25Q32_CMD_READ_SFDP             0x5A

#define W25Q32_CMD_ERASE_SECURITY_REG    0x44
#define W25Q32_CMD_PROGRAM_SECURITY_REG  0x42
#define W25Q32_CMD_READ_SECURITY_REG     0x48

#define W25Q32_CMD_ENABLE_RESET          0x66
#define W25Q32_CMD_RESET                 0x99

/* ---- Status register 1 bits ---- */
#define W25Q32_SR1_BUSY                  0x01
#define W25Q32_SR1_WEL                   0x02
#define W25Q32_SR1_BP0                   0x04
#define W25Q32_SR1_BP1                   0x08
#define W25Q32_SR1_BP2                   0x10
#define W25Q32_SR1_TB                    0x20
#define W25Q32_SR1_SEC                   0x40
#define W25Q32_SR1_SRP                   0x80
#define W25Q32_SR1_BP_MASK               0x1C
#define W25Q32_SR1_PROTECT_MASK          0x9C

/* ---- Status register 2 bits ---- */
#define W25Q32_SR2_SRL                   0x01
#define W25Q32_SR2_QE                    0x02
#define W25Q32_SR2_LB1                   0x04
#define W25Q32_SR2_LB2                   0x08
#define W25Q32_SR2_LB3                   0x10
#define W25Q32_SR2_CMP                   0x20
#define W25Q32_SR2_SUS                   0x40

/* ---- Status register 3 bits ---- */
#define W25Q32_SR3_WPS                   0x04
#define W25Q32_SR3_DRV0                  0x10
#define W25Q32_SR3_DRV1                  0x20
#define W25Q32_SR3_DRV_MASK              0x30

/* ---- Geometry ---- */
#define W25Q32_PAGE_SIZE                 256u
#define W25Q32_SECTOR_SIZE               4096u
#define W25Q32_BLOCK32_SIZE              32768u
#define W25Q32_BLOCK64_SIZE              65536u
#define W25Q32_CAPACITY                  (4u * 1024u * 1024u)

/* ---- JEDEC ID (W25Q32JV) ---- */
#define W25Q32_JEDEC_MFG                0xEF
#define W25Q32_JEDEC_TYPE               0x40
#define W25Q32_JEDEC_CAP_32             0x16

/* Number of bytes in a unique ID. */
#define W25Q32_UNIQUE_ID_LEN            8u

#endif /* EDEV_W25Q32_REGS_H */