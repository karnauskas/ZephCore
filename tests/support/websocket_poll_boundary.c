#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
enum { ZSOCK_POLLIN = 1, ZSOCK_POLLOUT = 2, ZSOCK_POLLHUP = 4 };
enum { ZFD_IOCTL_SET_LOCK };
#define CONFIG_ZVFS_POLL_MAX 4
#define ARG_UNUSED(x) (void)(x)
#define zsock_pollfd zvfs_pollfd
struct zvfs_pollfd { int fd; short events, revents; };
struct k_poll_event { int unused; };
struct websocket_context { int real_sock; struct { size_t count; } recv_buf; };
struct fd_op_vtable {
	int (*poll_prepare)(void *, struct zvfs_pollfd *, struct k_poll_event **, struct k_poll_event *);
	int (*poll_update)(void *, struct zvfs_pollfd *, struct k_poll_event **);
	int (*poll_offload)(void *, struct zvfs_pollfd *, int, int);
};
static struct websocket_context ws;
static int result, timeout_seen, bookkeeping, errno_value;
static short underlying_events;
static int underlying_prepare(void *obj, struct zvfs_pollfd *pfd, struct k_poll_event **pev,
			      struct k_poll_event *end)
{
	(void)obj; (void)pev; (void)end;
	pfd->revents = underlying_events;
	++bookkeeping;
	return result;
}
static int underlying_update(void *obj, struct zvfs_pollfd *pfd, struct k_poll_event **pev)
{
	(void)obj; (void)pev;
	pfd->revents = underlying_events;
	++bookkeeping;
	return result;
}
static int underlying_offload(void *obj, struct zvfs_pollfd *fds, int count, int timeout)
{
	(void)obj;
	timeout_seen = timeout;
	for (int i = 0; i < count; ++i) {
		assert(fds[i].fd == 1);
		fds[i].revents = underlying_events;
	}
	return result;
}
static const struct fd_op_vtable websocket_fd_op_vtable = { NULL, NULL, NULL };
static const struct fd_op_vtable underlying_vtable = {
	underlying_prepare, underlying_update, underlying_offload };
static void *zvfs_get_fd_obj(int fd, const struct fd_op_vtable *vtable, int err)
{
	(void)vtable; (void)err;
	return fd == 2 ? &ws : NULL;
}
static void *zvfs_get_fd_obj_and_vtable(int fd, const struct fd_op_vtable **vtable, void *lock)
{
	(void)lock;
	assert(fd == 1);
	*vtable = &underlying_vtable;
	return &ws;
}
static int zvfs_fdtable_call_poll_prepare(const struct fd_op_vtable *vtable, void *obj,
	struct zvfs_pollfd *pfd, struct k_poll_event **pev, struct k_poll_event *end)
{
	return vtable->poll_prepare(obj, pfd, pev, end);
}
static int zvfs_fdtable_call_poll_update(const struct fd_op_vtable *vtable, void *obj,
	struct zvfs_pollfd *pfd, struct k_poll_event **pev)
{
	return vtable->poll_update(obj, pfd, pev);
}
static int zvfs_fdtable_call_poll_offload(const struct fd_op_vtable *vtable, void *obj,
	struct zvfs_pollfd *fds, int nfds, int timeout)
{
	return vtable->poll_offload(obj, fds, nfds, timeout);
}
#undef errno
#define errno errno_value
#include "websocket_poll.inc"
static int prepare(struct zvfs_pollfd *fd)
{
	struct k_poll_event events[1], *pev = events;
	return websocket_poll_prepare_vmeth(&ws, fd, &pev, events + 1);
}
static int update(struct zvfs_pollfd *fd)
{
	struct k_poll_event events[1], *pev = events;
	return websocket_poll_update_vmeth(&ws, fd, &pev);
}
static void reset(void)
{
	ws = (struct websocket_context){ 1, { 9 } };
	result = 0; underlying_events = 0; timeout_seen = -1; bookkeeping = 0;
}

int test_websocket_native_poll(void) {
	reset();
	struct zvfs_pollfd fd = { 2, ZSOCK_POLLIN, 0 };
	// Three one-byte frames remain after the first CONNACK byte was read.
	for (int i = 0; i < 3; ++i) {
		assert(prepare(&fd) == -EALREADY);
		result = -EAGAIN;
		assert(update(&fd) == 0);
		assert(fd.revents & ZSOCK_POLLIN);
		ws.recv_buf.count -= 3;
		result = 0;
	}
	assert(bookkeeping == 6);
	assert(prepare(&fd) == 0);
	assert(update(&fd) == 0);
	assert(fd.revents == 0);
	ws.recv_buf.count = 3;
	fd.events = ZSOCK_POLLOUT;
	assert(prepare(&fd) == 0);
	fd.events = ZSOCK_POLLIN;
	result = -EBADF;
	assert(update(&fd) == -EBADF);
	assert(prepare(&fd) == -EBADF);
	return 1;
}

int test_websocket_offload_poll(void) {
	reset();
	struct zvfs_pollfd fd = { 2, ZSOCK_POLLIN, 0 };
	assert(websocket_poll_offload(&fd, 1, 5000) == 1);
	assert(timeout_seen == 0 && fd.fd == 2 && fd.revents == ZSOCK_POLLIN);
	underlying_events = ZSOCK_POLLHUP; result = 1;
	assert(websocket_poll_offload(&fd, 1, 5000) == 1);
	assert(fd.revents == (ZSOCK_POLLHUP | ZSOCK_POLLIN));
	result = -1;
	assert(websocket_poll_offload(&fd, 1, 5000) == -1);
	assert(fd.fd == 2);
	result = 0; underlying_events = 0; ws.recv_buf.count = 0;
	assert(websocket_poll_offload(&fd, 1, 5000) == 0);
	assert(timeout_seen == 5000 && fd.revents == 0 && fd.fd == 2);
	ws.recv_buf.count = 3; fd.events = ZSOCK_POLLOUT;
	assert(websocket_poll_offload(&fd, 1, 5000) == 0);
	assert(timeout_seen == 5000 && fd.revents == 0);
	return 1;
}
