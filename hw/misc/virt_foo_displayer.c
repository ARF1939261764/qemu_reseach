
#include "qemu/osdep.h"
#include "exec/cpu-common.h"
#include "exec/hwaddr.h"
#include "qemu/log.h"
#include "qemu/main-loop.h"
#include "qemu/thread.h"
#include "hw/ptimer.h"
#include "hw/misc/virt_foo.h"
#include "qemu/typedefs.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "hw/misc/virt_foo_displayer.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#define WIDTH  320
#define HEIGHT 240
#define PIXEL_SIZE sizeof(uint32_t)
#define BUF_SIZE (WIDTH * HEIGHT * PIXEL_SIZE)




//*************************************************************************
//timer
//*************************************************************************
ptimer_state *ptimer_ptr;

// static void virt_foo_timer_cb(void *opaque){
//   VirtFooState *s = (VirtFooState *)opaque;
//   // qemu_log("virt_foo_timer_cb,i=%d\n",i++);
//   // virt_foo_displayer_ref();
//   qemu_mutex_lock(&s->disp.mutex_displayer);
//           XEvent event;
//           memset(&event, 0, sizeof(event));
//           event.type = ClientMessage;
//           event.xclient.window = s->disp.win;          // 目标窗口
//           event.xclient.message_type = s->disp.event_custom_redraw; // 自定义事件标识
//           event.xclient.format = 32;
//           XSendEvent(
//               s->disp.display, s->disp.win,
//               False, // 是否只发送给窗口的子窗口
//               NoEventMask, // 事件掩码
//               &event
//           );
//           XFlush(s->disp.display);
          
//   qemu_mutex_unlock(&s->disp.mutex_displayer);
// }

// static void virt_foo_timer_init(VirtFooState *s){
//   ptimer_ptr = ptimer_init(virt_foo_timer_cb,s,PTIMER_POLICY_CONTINUOUS_TRIGGER);
//   ptimer_transaction_begin(ptimer_ptr);
//   ptimer_set_freq(ptimer_ptr, 100);
//   ptimer_run(ptimer_ptr,0);
//   ptimer_transaction_commit(ptimer_ptr);
// }

// 绘制位图数组到 X11 窗口
static void draw_bitmap_to_window(VirtFooState *s) {

    // pthread_mutex_lock(&g_buf_mutex); // 保护位图数据（防止绘制时被修改）



    if (!s->disp.ximage) {
        fprintf(stderr, "Failed to create XImage\n");
        return;
    }

    // 2. 将 XImage 绘制到窗口（从(0,0)开始）
    XPutImage(
        s->disp.display,
        s->disp.win,    // 目标窗口
        s->disp.gc,        // 图形上下文
        s->disp.ximage,      // 要绘制的 XImage
        0, 0,        // 源图像的起始坐标（x,y）
        0, 0,        // 目标窗口的起始坐标（x,y）
        s->regs_hold.width, s->regs_hold.height // 绘制的宽高
    );


    // 4. 强制刷新 X11 缓冲区（确保立即显示）
    // XFlush(s->disp.display);

    // pthread_mutex_unlock(&g_buf_mutex);
}

static void virt_foo_displayer_ref(VirtFooState *s) {
    // int screen = DefaultScreen(s->disp.display);
    // Colormap colormap = DefaultColormap(s->disp.display, screen);  // 关键：正确的颜色映射
    // unsigned long black_pixel = BlackPixel(s->disp.display, screen);
    hwaddr plen;
    plen = s->regs_hold.width*s->regs_hold.height*4;
    s->disp.buffer = cpu_physical_memory_map((((size_t)s->regs_hold.buffer_h << 32) | s->regs_hold.buffer_l),&plen,true);

    // 1. 创建 XImage：关联位图缓冲区
    s->disp.ximage = XCreateImage(
        s->disp.display,
        DefaultVisual(s->disp.display, DefaultScreen(s->disp.display)),
        24, // 颜色深度（24位RGB，忽略Alpha）
        ZPixmap, // 像素格式（连续内存）
        0,       // 字节序偏移
        (char*)s->disp.buffer, // 位图数据指针
        s->regs_hold.width,   // 宽度
        s->regs_hold.height,  // 高度
        32,      // 每个扫描线的位数（32位对齐）
        s->regs_hold.width * PIXEL_SIZE // 每行字节数
    );

        // if (event.type == Expose) {
            if (!s->disp.gc) {
                fprintf(stderr, "❌ 创建 GC 失败！\n");
                XCloseDisplay(s->disp.display);
                exit(1);
            }
            draw_bitmap_to_window(s);

            // // -------------------------- 关键：稳定设置填充颜色 --------------------------
            // XColor target_color;

            // // 方法1：优先通过颜色名查询（兼容所有颜色深度）
            // if (XLookupColor(s->disp.display, colormap, "blue", &target_color, &target_color)) {
            //     target_color.red = (255) << 8;    // 红色通道（示例用蓝色，这里 R=0）
            //     target_color.green = (0) << 8;    // 绿色通道
            //     target_color.blue = (255) << 8;   // 蓝色通道（255=0xFF，满值）
            //     target_color.flags = DoRed | DoGreen | DoBlue;  // 必须指定使用 RGB
            //     target_color.pixel = 0xFF0000;
            //     // printf("✅ 成功查询颜色 'blue'，像素值：%lu\n", target_color.pixel);
            // } else {
            //     // 方法2：fallback 手动设置 RGB（适配 24/32 位色，兼容性强）
            //     target_color.red = (255) << 8;    // 红色通道（示例用蓝色，这里 R=0）
            //     target_color.green = (0) << 8;    // 绿色通道
            //     target_color.blue = (255) << 8;   // 蓝色通道（255=0xFF，满值）
            //     target_color.flags = DoRed | DoGreen | DoBlue;  // 必须指定使用 RGB

            //     // 从颜色映射中分配颜色
            //     if (XAllocColor(s->disp.display, colormap, &target_color)) {
            //         printf("✅ 手动分配颜色成功，像素值：%lu\n", target_color.pixel);
            //     } else {
            //         // 终极 fallback：使用系统预定义的蓝色（若支持）
            //         target_color.pixel = 0x0000FF;  // 24位色蓝色（R=0, G=0, B=255）
            //         printf("⚠️  颜色查询/分配失败，使用 fallback 蓝色：0x0000FF\n");
            //     }
            // }

            // // 设置 GC 前景色（填充色）
            // XSetForeground(s->disp.display, s->disp.gc, target_color.pixel);

            // // -------------------------- 绘制实心矩形 --------------------------
            // XFillRectangle(
            //     s->disp.display,    // 连接句柄
            //     s->disp.win,        // 绘图目标（窗口）
            //     s->disp.gc,         // 已设置颜色的 GC
            //     100, 100,   // 左上角坐标 (100,100)
            //     300, 200    // 宽 300，高 200
            // );

            // // 可选：绘制黑色边框（确认矩形位置）
            // XSetForeground(s->disp.display, s->disp.gc, black_pixel);
            // // XDrawRectangle(display, win, gc, 100, 100, 300, 200);
            XFlush(s->disp.display);
            // XDestroyImage(s->disp.ximage);
            cpu_physical_memory_unmap(s->disp.buffer, plen, true, plen);

}

static void virt_foo_create_displayer(VirtFooState *s) {
    // 1. 打开 X 服务器连接
    XInitThreads();
    s->disp.display = XOpenDisplay(NULL);
    if (!s->disp.display) {
        fprintf(stderr, "❌ 无法连接到 X 服务器！\n");
        exit(1);
    }

    // 2. 核心参数初始化（确保正确获取屏幕和颜色映射）
    int screen = DefaultScreen(s->disp.display);
    Window root = DefaultRootWindow(s->disp.display);
    unsigned long white_pixel = WhitePixel(s->disp.display, screen);
    int win_width = s->regs_hold.width, win_height = s->regs_hold.height;

    // 3. 创建窗口（用白色背景，避免与黑色矩形重叠）
    XSetWindowAttributes win_attr;
    win_attr.background_pixel = white_pixel;  // 窗口背景设为白色（凸显彩色矩形）
    win_attr.event_mask = ExposureMask | ButtonPressMask | PointerMotionMask; 
    unsigned long valuemask = CWBackPixel | CWEventMask;

    s->disp.win = XCreateWindow(
        s->disp.display, root, 0, 0, win_width, win_height, 2,
        CopyFromParent, InputOutput, CopyFromParent,
        valuemask, &win_attr
    );
    XMapWindow(s->disp.display, s->disp.win);  // 必须映射窗口才能显示
    XFlush(s->disp.display);
    s->disp.event_custom_exit   = XInternAtom(s->disp.display, "event_custom_exit", False);
    s->disp.event_custom_redraw = XInternAtom(s->disp.display, "event_custom_redraw", False);
    s->disp.gc = XCreateGC(s->disp.display, s->disp.win, 0, NULL);



}
static void lv_x11_set_fixed_size(VirtFooState *s) {
    XSizeHints size_hints;
    
    /* 初始化尺寸提示 */
    size_hints.flags = PMinSize | PMaxSize;  // 启用最小/最大尺寸限制
    size_hints.min_width  = 1024;    // 最小宽度 = 固定宽度
    size_hints.max_width  = 1024;    // 最大宽度 = 固定宽度
    size_hints.min_height = 720;    // 最小高度 = 固定高度
    size_hints.max_height = 720;    // 最大高度 = 固定高度

    /* 将尺寸提示应用到窗口 */
    XSetWMNormalHints(s->disp.display, s->disp.win, &size_hints);
    XFlush(s->disp.display);  // 立即刷新X11请求
}
static void *virt_foo_displayer_main(void *arg) {
  VirtFooState *s = (VirtFooState *)arg;
    int i=0;
  qemu_log("virt_foo_displayer_main : hello world\r\n");
  qemu_mutex_init(&s->disp.mutex_displayer);
  virt_foo_create_displayer(s);
  lv_x11_set_fixed_size(s);
  
  // virt_foo_timer_init(s);
  s->disp.init_done = 1;
  XEvent event;
  while (1) {
    XNextEvent(s->disp.display, &event);
    qemu_mutex_lock(&s->disp.mutex_displayer);
    switch (event.type) {
      case Expose:
        virt_foo_displayer_ref(s);
        break;
      case KeyPress:
        qemu_log("按键被按下\n");
        break;
      case ClientMessage:
        if ((Atom)event.xclient.message_type == s->disp.event_custom_exit){
          qemu_log("virt_foo_displayer_main:exit\n");
          XCloseDisplay(s->disp.display);
        }
        if ((Atom)event.xclient.message_type == s->disp.event_custom_redraw){
          virt_foo_displayer_ref(s);
          qemu_log("%d\n",i++);
        }
        break;
      case MotionNotify:
        // s->disp.buffer[event.xcrossing.y*s->regs_hold.width + event.xcrossing.x] = 0xFF0000;
        break;
      default:
        qemu_log("event:%08x\n",event.type);
        break;
    }
    qemu_mutex_unlock(&s->disp.mutex_displayer);
  }

  return NULL;
}

QemuThread virt_foo_displayer_init(VirtFooState *s) {
  QemuThread thread_handler;
  s->disp.init_done = 0;
  qemu_thread_create(&thread_handler, "virt_foo_displayer",
                     virt_foo_displayer_main, s, QEMU_THREAD_DETACHED);
  while(!s->disp.init_done);
  return thread_handler;
}
