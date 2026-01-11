#ifndef __VIRT_FOO_H
#define __VIRT_FOO_H

#include "qemu/osdep.h"
#include "hw/hw.h"
#include "hw/sysbus.h"
#include "qemu/bitops.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include <X11/Xlib.h>
#include <stdint.h>
#include <unistd.h>
#include "qemu/log.h"
#include "qemu/thread.h"

#define TYPE_VIRT_FOO          "virt-foo"
#define VIRT_FOO(obj)          OBJECT_CHECK(VirtFooState, (obj), TYPE_VIRT_FOO)

#define CHIP_ID                                 0xf001

/* Register map */

#define VIRT_FOO_CTRL                           (0x00)
#define VIRT_FOO_FPS                            (0x04)
#define VIRT_FOO_WIDTH                          (0x08)
#define VIRT_FOO_HEIGHT                         (0x0C)
#define VIRT_FOO_BUFFER_L                       (0x10)
#define VIRT_FOO_BUFFER_H                       (0x14)
#define VIRT_FOO_ID                             (0x40)

#define VIRT_FOO_CTRL_ENABLE                    (1 << 0)
#define VIRT_FOO_CTRL_REDRAW                    (1 << 8)

#define VIRT_FOO_INTR_CTRL_TOUCH_PRESS          (1 << 0)
#define VIRT_FOO_INTR_CTRL_TOUCH_RELEASE        (1 << 1)
#define VIRT_FOO_INTR_CTRL_TOUCH_PRESS_MOVE     (1 << 2)
#define VIRT_FOO_INTR_CTRL_TOUCH_RELEASE_MOVE   (1 << 3)
#define VIRT_FOO_INTR_CTRL_MOUSE_PRESS          (1 << 8)
#define VIRT_FOO_INTR_CTRL_MOUSE_RELEASE        (1 << 9)
#define VIRT_FOO_INTR_CTRL_MOUSE_MOVE           (1 << 10)
#define VIRT_FOO_INTR_CTRL_DISP_START           (1 << 31)

#define VIRT_FOO_INTR_STATUS_TOUCH_PRESS        (1 << 0)
#define VIRT_FOO_INTR_STATUS_TOUCH_RELEASE      (1 << 1)
#define VIRT_FOO_INTR_STATUS_TOUCH_PRESS_MOVE   (1 << 2)
#define VIRT_FOO_INTR_STATUS_TOUCH_RELEASE_MOVE (1 << 3)
#define VIRT_FOO_INTR_STATUS_MOUSE_PRESS        (1 << 8)
#define VIRT_FOO_INTR_STATUS_MOUSE_RELEASE      (1 << 9)
#define VIRT_FOO_INTR_STATUS_MOUSE_MOVE         (1 << 10)
#define VIRT_FOO_INTR_STATUS_DISP_START         (1 << 31)


typedef struct{
  uint32_t ctrl;//enable、redraw
  uint32_t width;
  uint32_t height;
  uint32_t fps;
  uint32_t buffer_l;
  uint32_t buffer_h;
  uint32_t touch_status;
  uint32_t touch_x;
  uint32_t touch_y;
  uint32_t id;
}virt_foo_register_t;

typedef struct {
  SysBusDevice parent_obj;
  MemoryRegion iomem;
  qemu_irq irq;
  MemoryRegion *system_memory;
  AddressSpace *as;
  virt_foo_register_t regs;
  virt_foo_register_t regs_hold;
  QemuThread displayer_thread;
  struct {
    Display *display;
    Window win;
    GC gc;
    uint32_t *g_bitmap_buf;
    Atom event_custom_exit;
    Atom event_custom_redraw;
    uint32_t *buffer;
    XImage* ximage;
    QemuMutex mutex_displayer;
    volatile int32_t init_done;
  }disp;
}VirtFooState;

#endif
