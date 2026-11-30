/* printf → USART3 (J1 debug-csatlakozó), blokkoló, rövid időkorláttal. A többi syscall: nosys.specs. */
#include <errno.h>
#include <sys/stat.h>

#include "board.h"

extern UART_HandleTypeDef board_uart;

int _write(int fd, const char *buf, int len)
{
    (void)fd;
    if (board_uart.Instance) HAL_UART_Transmit(&board_uart, (const uint8_t *)buf, (uint16_t)len, 20);
    return len;
}

int _isatty(int fd)
{
    (void)fd;
    return 1;
}
