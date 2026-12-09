#ifndef EDEV_DS18B20_REGS_H
#define EDEV_DS18B20_REGS_H

#include <stdint.h>

/* ROM family code */
#define DS18B20_FAMILY_CODE        0x28

/* ROM commands */
#define DS18B20_CMD_SEARCH_ROM     0xF0
#define DS18B20_CMD_READ_ROM       0x33
#define DS18B20_CMD_MATCH_ROM      0x55
#define DS18B20_CMD_SKIP_ROM       0xCC
#define DS18B20_CMD_ALARM_SEARCH   0xEC

/* Function commands */
#define DS18B20_CMD_CONVERT_T      0x44
#define DS18B20_CMD_WRITE_SCRATCH  0x4E
#define DS18B20_CMD_READ_SCRATCH   0xBE
#define DS18B20_CMD_COPY_SCRATCH   0x48
#define DS18B20_CMD_RECALL_E2      0xB8
#define DS18B20_CMD_READ_POWER     0xB4

/* Scratchpad layout */
#define DS18B20_SCRATCH_TEMP_LSB   0
#define DS18B20_SCRATCH_TEMP_MSB   1
#define DS18B20_SCRATCH_TH         2
#define DS18B20_SCRATCH_TL         3
#define DS18B20_SCRATCH_CONFIG     4
#define DS18B20_SCRATCH_CRC        8
#define DS18B20_SCRATCHPAD_LEN     9

/* Configuration register: resolution in bits 6:5 */
#define DS18B20_CONFIG_RES_MASK    0x60
#define DS18B20_CONFIG_RES_9BIT    0x00
#define DS18B20_CONFIG_RES_10BIT   0x20
#define DS18B20_CONFIG_RES_11BIT   0x40
#define DS18B20_CONFIG_RES_12BIT   0x60
#define DS18B20_CONFIG_DEFAULT     0x7F

/* Conversion time in milliseconds for each resolution */
#define DS18B20_CONV_MS_9BIT       94
#define DS18B20_CONV_MS_10BIT      188
#define DS18B20_CONV_MS_11BIT      375
#define DS18B20_CONV_MS_12BIT      750

/* Raw temperature is 1/16 degree C; the power-on value is +85 C. */
#define DS18B20_RAW_PER_C          16
#define DS18B20_RAW_POWER_ON       0x0550

#endif /* EDEV_DS18B20_REGS_H */
