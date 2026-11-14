/* qspi_flash - W25Q128 over QUADSPI. STUB until the flash is wired. */
#ifndef QSPI_FLASH_H
#define QSPI_FLASH_H
#include <stdint.h>
int      qspi_flash_init(void);
uint32_t qspi_flash_jedec_id(void);   /* 0xEF4018 expected for a W25Q128 */
#endif
