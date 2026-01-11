/*
 * Virtual Foo Device
 *
 * Copyright (c) 2017 Milo Kim <woogyom.kim@gmail.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 *
 */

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
#include "hw/misc/virt_foo.h"
#include "hw/misc/virt_foo_displayer.h"
#include "qemu/thread.h"

//*************************************************************************
//virt_foo_read
//*************************************************************************
static uint64_t virt_foo_read(void *opaque, hwaddr offset, unsigned size)
{
    virt_foo_register_t *regs = &(((VirtFooState *)opaque)->regs);
    uint32_t value;
    value = 0xcccccccc;
    switch (offset) {
      case VIRT_FOO_CTRL:
        value = regs->ctrl;
        break;
      case VIRT_FOO_FPS:
        value = regs->fps;
        break;
      case VIRT_FOO_WIDTH:
        value = regs->width;
        break;
      case VIRT_FOO_HEIGHT:
        value = regs->height;
        break;
      case VIRT_FOO_BUFFER_L:
        value = regs->buffer_l;
        break;
      case VIRT_FOO_BUFFER_H:
        value = regs->buffer_h;
        break;
      case VIRT_FOO_ID:
        value = regs->id;
        break;
      default:
        value = 0xcccccccc;
        break;
    }
    return value;
}

static void virt_foo_write(void *opaque, hwaddr offset, uint64_t value,
                          unsigned size)
{
    VirtFooState *s = (VirtFooState *)opaque;
    virt_foo_register_t *regs = &(((VirtFooState *)opaque)->regs);
    switch (offset) {
      case VIRT_FOO_CTRL:
        if((value & VIRT_FOO_CTRL_ENABLE) && !(regs->ctrl & VIRT_FOO_CTRL_ENABLE)){
          if(
            (regs->fps    >=     1) && 
            (regs->fps    <=   100) && 
            (regs->width  >=    32) &&
            (regs->width  <=  1920) &&
            (regs->height >=    32) &&
            (regs->height <=  1080)
          ){
            //create displayer thread
            s->regs_hold = s->regs;
            s->displayer_thread = virt_foo_displayer_init(s);
          }
          else{
            qemu_log("virt_foo:parameter invalid,displayer startup fail!\n");
          }
        }
        if(!(value & VIRT_FOO_CTRL_ENABLE) && (regs->ctrl & VIRT_FOO_CTRL_ENABLE)){
          //close displayer thread
          XEvent event;
          memset(&event, 0, sizeof(event));
          event.type = ClientMessage;
          event.xclient.window = s->disp.win;          // 目标窗口
          event.xclient.message_type = s->disp.event_custom_exit; // 自定义事件标识
          event.xclient.format = 32;
          XSendEvent(
              s->disp.display, s->disp.win,
              False, // 是否只发送给窗口的子窗口
              NoEventMask, // 事件掩码
              &event
          );
          XFlush(s->disp.display);
        }
        if((value & VIRT_FOO_CTRL_REDRAW) && (regs->ctrl & VIRT_FOO_CTRL_ENABLE)){
          //redraw
          XEvent event;
          memset(&event, 0, sizeof(event));
          event.type = ClientMessage;
          event.xclient.window = s->disp.win;          // 目标窗口
          event.xclient.message_type = s->disp.event_custom_redraw; // 自定义事件标识
          event.xclient.format = 32;
          qemu_mutex_lock(&s->disp.mutex_displayer);
          XSendEvent(
              s->disp.display, s->disp.win,
              False, // 是否只发送给窗口的子窗口
              NoEventMask, // 事件掩码
              &event
          );
          XFlush(s->disp.display);
          qemu_mutex_unlock(&s->disp.mutex_displayer);
        }
        regs->ctrl = value;
        break;
      case VIRT_FOO_FPS:
        regs->fps = value;
        break;
      case VIRT_FOO_WIDTH:
        regs->width = value;
        break;
      case VIRT_FOO_HEIGHT:
        regs->height = value;
        break;
      case VIRT_FOO_BUFFER_L:
        regs->buffer_l = value;
        s->regs_hold.buffer_l = value;
        break;
      case VIRT_FOO_BUFFER_H:
        regs->buffer_h = value;
        s->regs_hold.buffer_h = value;
        break;
      default:
        //none
        break;
    }
    qemu_log("virt_foo_write,addr=0x%04x,data=0x%08x\n",(uint32_t)offset,(uint32_t)value);
}

static const MemoryRegionOps virt_foo_ops = {
    .read = virt_foo_read,
    .write = virt_foo_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
};

static void virt_foo_realize(DeviceState *d, Error **errp)
{
    VirtFooState *s = VIRT_FOO(d);
    SysBusDevice *sbd = SYS_BUS_DEVICE(d);

    memory_region_init_io(&s->iomem, OBJECT(s), &virt_foo_ops, s,
                          TYPE_VIRT_FOO, 0x1000000);
    sysbus_init_mmio(sbd, &s->iomem);
    sysbus_init_irq(sbd, &s->irq);

    s->regs.ctrl = 0;
    s->regs.fps = 60;
    s->regs.id  = CHIP_ID;
    s->regs.height = 720;
    s->regs.width  = 1024;
    s->regs.buffer_l = 0x90000000;
    s->regs.buffer_h = 0x00000000;
    s->system_memory = get_system_memory();
    s->as = &address_space_memory;
}

static void virt_foo_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = virt_foo_realize;
}

static const TypeInfo virt_foo_info = {
    .name          = TYPE_VIRT_FOO,
    .parent        = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(VirtFooState),
    .class_init    = virt_foo_class_init
};

static void virt_foo_register_types(void)
{
    type_register_static(&virt_foo_info); 
}

type_init(virt_foo_register_types) 
