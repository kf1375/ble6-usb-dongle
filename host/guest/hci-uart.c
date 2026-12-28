// SPDX-License-Identifier: GPL-2.0-or-later
/* Attach the DK's H4 port to the Linux HCI UART line discipline. */
#include <fcntl.h>
#include <linux/tty.h>
#include <signal.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define HCIUARTSETPROTO _IOW('U', 200, int)
#define HCI_UART_H4 0

static volatile sig_atomic_t done;
static void finish(int sig)
{
	(void)sig;
	done = 1;
}

int main(int argc, char **argv)
{
	struct termios orig, tty;
	int prev, disc = N_HCI;
	int ret = 1;

	if (argc != 2) {
		fprintf(stderr, "usage: hci-uart /dev/ttyACM1\n");
		return 2;
	}
	int fd = open(argv[1], O_RDWR | O_NOCTTY | O_CLOEXEC);
	if (fd < 0 || tcgetattr(fd, &orig) || ioctl(fd, TIOCGETD, &prev)) {
		perror(argv[1]);
		return 1;
	}
	if (prev != N_TTY || ioctl(fd, TIOCEXCL)) {
		fprintf(stderr, "UART unavailable\n");
		return 1;
	}
	signal(SIGINT, finish);
	signal(SIGTERM, finish);
	tty = orig;
	cfmakeraw(&tty);
	tty.c_cflag &= ~CSTOPB;
	tty.c_cflag |= CRTSCTS | CLOCAL | CREAD;
	if (cfsetspeed(&tty, B1000000) || tcsetattr(fd, TCSAFLUSH, &tty) ||
	    ioctl(fd, TIOCSETD, &disc) ||
	    ioctl(fd, HCIUARTSETPROTO, HCI_UART_H4)) {
		perror("HCI UART setup");
	} else {
		puts("H4 attached at 1 Mbaud");
		while (!done)
			sleep(1);
		ret = 0;
	}
	ioctl(fd, TIOCSETD, &prev);
	tcsetattr(fd, TCSAFLUSH, &orig);
	close(fd);
	return ret;
}
