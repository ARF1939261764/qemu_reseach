#ifndef __VIRT_FOO_DISPLAYER_H
#define __VIRT_FOO_DISPLAYER_H

#include "qemu/osdep.h"
#include "qemu/thread.h"
#include "hw/misc/virt_foo.h"

QemuThread virt_foo_displayer_init(VirtFooState *s);

void virt_foo_displayer_run(void);
void virt_foo_displayer_stop(void);
void virt_foo_displayer_deinit(void);

#endif
