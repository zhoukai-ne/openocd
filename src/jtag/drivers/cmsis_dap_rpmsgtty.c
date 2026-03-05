// SPDX-License-Identifier: GPL-2.0-or-later

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>
#include <helper/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <string.h>
#include <errno.h>
#include "cmsis_dap.h"

char *default_device = "/dev/ttyRPMSG0";

struct cmsis_dap_backend_data {
	int fd;
};

static void cmsis_dap_rpmsgtty_close(struct cmsis_dap *dap);
static int cmsis_dap_rpmsgtty_alloc(struct cmsis_dap *dap, unsigned int pkt_sz);

static int cmsis_dap_rpmsgtty_open(struct cmsis_dap *dap, uint16_t vids[], uint16_t pids[], const char *serial)
{
	int fd;
	char *file;

	if (serial) 
	{
		file = serial;
	} else {
		file = default_device;
	}

	fd = open(file, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        LOG_ERROR("unable to open ttyRPMSG");
        return -1;
    }

	dap->bdata = malloc(sizeof(struct cmsis_dap_backend_data));
	if (!dap->bdata) {
		LOG_ERROR("unable to allocate memory");
		return ERROR_FAIL;
	}

	unsigned int packet_size = 64;

	dap->bdata->fd = fd;

	int retval = cmsis_dap_rpmsgtty_alloc(dap, packet_size);
	if (retval != ERROR_OK) {
		cmsis_dap_rpmsgtty_close(dap);
		return ERROR_FAIL;
	}
	return ERROR_OK;
}

static void cmsis_dap_rpmsgtty_close(struct cmsis_dap *dap)
{
	close(dap->bdata->fd);
	free(dap->bdata);
	dap->bdata = NULL;
	free(dap->packet_buffer);
	dap->packet_buffer = NULL;
}

static int cmsis_dap_rpmsgtty_read(struct cmsis_dap *dap, int timeout_ms)
{
	int fd = dap->bdata->fd;
	struct termios tty;
	tcgetattr(fd, &tty);

	tty.c_lflag &= ~(ICANON | ECHO | ISIG);

	tty.c_cc[VTIME] = timeout_ms; 
	tty.c_cc[VMIN] = 0;

	tcsetattr(fd, TCSANOW, &tty);
	int retval = read(fd, dap->packet_buffer,  dap->packet_buffer_size);
	if (retval  == 0) {
		return ERROR_TIMEOUT_REACHED;
	} else if (retval < 0) {
		LOG_ERROR("error reading data");
		return ERROR_FAIL;
	}
	return retval;
}

static int cmsis_dap_rpmsgtty_write(struct cmsis_dap *dap, int txlen, int timeout_ms)
{
	int fd = dap->bdata->fd;
	
	int retval = write(fd, dap->packet_buffer, txlen);
	if (retval < 0) {
		LOG_ERROR("error writing data");
		return ERROR_FAIL;
	}
	LOG_DEBUG("rpmsgtty write %d bytes.\n", retval);
	return retval;
}

static int cmsis_dap_rpmsgtty_alloc(struct cmsis_dap *dap, unsigned int pkt_sz)
{
	uint8_t *buf = malloc(pkt_sz);
	if (!buf) {
		LOG_ERROR("unable to allocate CMSIS-DAP packet buffer");
		return ERROR_FAIL;
	}

	dap->packet_buffer = buf;
	dap->packet_size = pkt_sz;
	dap->packet_buffer_size = pkt_sz;

	dap->command = dap->packet_buffer;
	dap->response = dap->packet_buffer;

	return ERROR_OK;
}

const struct cmsis_dap_backend cmsis_dap_rpmsgtty_backend = {
	.name = "rpmsgtty",
	.open = cmsis_dap_rpmsgtty_open,
	.close = cmsis_dap_rpmsgtty_close,
	.read = cmsis_dap_rpmsgtty_read,
	.write = cmsis_dap_rpmsgtty_write,
	.packet_buffer_alloc = cmsis_dap_rpmsgtty_alloc,
};
