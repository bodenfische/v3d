#include <X11/Xlib.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

#define W 640
#define H 480
#define S 100.0

typedef struct { double x, y, z; } V;

static V rotate(V v, double ax, double ay)
{
    double cx = cos(ax), sx = sin(ax);
    double cy = cos(ay), sy = sin(ay);
    double x1 = v.x;
    double y1 = v.y * cx - v.z * sx;
    double z1 = v.y * sx + v.z * cx;
    V r;

    r.x = x1 * cy + z1 * sy;
    r.y = y1;
    r.z = -x1 * sy + z1 * cy;
    return r;
}

int main(void)
{
    Display *d;
    Window w;
    GC gc;
    int screen;
    int i;
    int px[8], py[8];
    double angle = 0.0;
    XEvent event;

    V vertices[8] = {
        {-1.0, -0.5, -0.5}, { 1.0, -0.5, -0.5},
        { 1.0,  0.5, -0.5}, {-1.0,  0.5, -0.5},
        {-1.0, -0.5,  0.5}, { 1.0, -0.5,  0.5},
        { 1.0,  0.5,  0.5}, {-1.0,  0.5,  0.5}
    };

    int edges[12][2] = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };

    d = XOpenDisplay(NULL);
    if (d == NULL) {
        fprintf(stderr, "Cannot open X display\n");
        return 1;
    }

    screen = DefaultScreen(d);
    w = XCreateSimpleWindow(
        d, RootWindow(d, screen), 10, 10, W, H, 1,
        BlackPixel(d, screen), WhitePixel(d, screen)
    );

    XStoreName(d, w, "v3d");
    XSelectInput(d, w, KeyPressMask);
    XMapWindow(d, w);

    gc = XCreateGC(d, w, 0, NULL);
    XSetForeground(d, gc, BlackPixel(d, screen));

    while (!XCheckMaskEvent(d, KeyPressMask, &event)) {
        XClearWindow(d, w);

        for (i = 0; i < 8; i++) {
            V r = rotate(vertices[i], 0.5, angle);
            px[i] = W / 2 + (int)(S * r.x);
            py[i] = H / 2 - (int)(S * r.y);
        }

        for (i = 0; i < 12; i++) {
            int a = edges[i][0];
            int b = edges[i][1];
            XDrawLine(d, w, gc, px[a], py[a], px[b], py[b]);
        }

        XFlush(d);
        angle += 0.03;
        usleep(30000);
    }

    XFreeGC(d, gc);
    XDestroyWindow(d, w);
    XCloseDisplay(d);
    return 0;
}
