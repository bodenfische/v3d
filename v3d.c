#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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

static void plot(XImage *img, float *zbuf, int x, int y, float z,
                 unsigned long color)
{
    int i;

    if (x < 0 || x >= W || y < 0 || y >= H)
        return;

    i = y * W + x;
    if (z >= zbuf[i]) {
        zbuf[i] = z;
        XPutPixel(img, x, y, color);
    }
}

static void render_triangle(XImage *img, float *zbuf,
    int x0, int y0, float z0,
    int x1, int y1, float z1,
    int x2, int y2, float z2,
    unsigned long color)
{
    int minx = x0, maxx = x0;
    int miny = y0, maxy = y0;
    int x, y;
    float den;

    if (x1 < minx) minx = x1;
    if (x2 < minx) minx = x2;
    if (x1 > maxx) maxx = x1;
    if (x2 > maxx) maxx = x2;
    if (y1 < miny) miny = y1;
    if (y2 < miny) miny = y2;
    if (y1 > maxy) maxy = y1;
    if (y2 > maxy) maxy = y2;

    if (minx < 0) minx = 0;
    if (miny < 0) miny = 0;
    if (maxx >= W) maxx = W - 1;
    if (maxy >= H) maxy = H - 1;
    if (minx > maxx || miny > maxy) return;

    den = (float)(y1 - y2) * (float)(x0 - x2)
        + (float)(x2 - x1) * (float)(y0 - y2);
    if (den == 0.0f) return;

    for (y = miny; y <= maxy; y++) {
        for (x = minx; x <= maxx; x++) {
            float a = ((float)(y1 - y2) * (float)(x - x2)
                      + (float)(x2 - x1) * (float)(y - y2)) / den;
            float b = ((float)(y2 - y0) * (float)(x - x2)
                      + (float)(x0 - x2) * (float)(y - y2)) / den;
            float c = 1.0f - a - b;

            if (a >= 0.0f && b >= 0.0f && c >= 0.0f) {
                float z = a * z0 + b * z1 + c * z2;
                plot(img, zbuf, x, y, z, color);
            }
        }
    }
}

static void render_line(XImage *img, float *zbuf,
    int x0, int y0, float z0,
    int x1, int y1, float z1,
    unsigned long color)
{
    int dx = x1 - x0;
    int dy = y1 - y0;
    int adx = abs(dx);
    int ady = abs(dy);
    int steps = adx > ady ? adx : ady;
    int i;

    if (steps == 0) {
        plot(img, zbuf, x0, y0, z0, color);
        return;
    }

    for (i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        int x = (int)(x0 + t * (float)dx + 0.5f);
        int y = (int)(y0 + t * (float)dy + 0.5f);
        float z = z0 + t * (z1 - z0);
        plot(img, zbuf, x, y, z, color);
    }
}

int main(void)
{
    Display *d;
    Window w;
    GC gc;
    int screen;
    int i;
    int px[8], py[8];
    float pz[8];
    double angle = 0.0;
    XEvent event;
    unsigned long black;
    unsigned long white;
    unsigned long solid;
    Colormap colormap;
    XColor color;
    XColor exact;
    float *zbuf;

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

    int face_vertices[4] = {4, 5, 6, 7};

    d = XOpenDisplay(NULL);
    if (d == NULL) {
        fprintf(stderr, "Cannot open X display\n");
        return 1;
    }

    screen = DefaultScreen(d);
    black = BlackPixel(d, screen);
    white = WhitePixel(d, screen);
    colormap = DefaultColormap(d, screen);
    if (XAllocNamedColor(d, colormap, "red", &color, &exact)) {
        solid = color.pixel;
    } else {
        solid = black;
    }

    w = XCreateSimpleWindow(
        d, RootWindow(d, screen), 10, 10, W, H, 1,
        black, white
    );

    XStoreName(d, w, "v3d");
    XSelectInput(d, w, KeyPressMask);
    XMapWindow(d, w);

    gc = XCreateGC(d, w, 0, NULL);

    zbuf = malloc((size_t)(W * H) * sizeof *zbuf);
    if (zbuf == NULL) {
        fprintf(stderr, "Cannot allocate depth buffer\n");
        XFreeGC(d, gc);
        XDestroyWindow(d, w);
        XCloseDisplay(d);
        return 1;
    }

    while (!XCheckMaskEvent(d, KeyPressMask, &event)) {
        XImage *img;
        int x, y;

        for (i = 0; i < W * H; i++)
            zbuf[i] = -FLT_MAX;

        for (i = 0; i < 8; i++) {
            V r = rotate(vertices[i], 0.5, angle);
            px[i] = W / 2 + (int)(S * r.x);
            py[i] = H / 2 - (int)(S * r.y);
            pz[i] = (float)r.z;
        }

        img = XCreateImage(
            d, DefaultVisual(d, screen), (unsigned int)DefaultDepth(d, screen),
            ZPixmap, 0, NULL, W, H, 32, 0
        );
        if (img == NULL)
            break;

        img->data = calloc(
            (size_t)img->bytes_per_line * (size_t)H, 1
        );
        if (img->data == NULL) {
            XDestroyImage(img);
            break;
        }

        for (y = 0; y < H; y++) {
            for (x = 0; x < W; x++)
                XPutPixel(img, x, y, white);
        }

        {
            int a = face_vertices[0];
            int b = face_vertices[1];
            int c = face_vertices[2];
            int e = face_vertices[3];

            render_triangle(img, zbuf,
                px[a], py[a], pz[a],
                px[b], py[b], pz[b],
                px[c], py[c], pz[c],
                solid);
            render_triangle(img, zbuf,
                px[a], py[a], pz[a],
                px[c], py[c], pz[c],
                px[e], py[e], pz[e],
                solid);
        }

        for (i = 0; i < 12; i++) {
            int a = edges[i][0];
            int b = edges[i][1];
            render_line(img, zbuf,
                px[a], py[a], pz[a],
                px[b], py[b], pz[b],
                black);
        }

        XPutImage(d, w, gc, img, 0, 0, 0, 0, W, H);
        XFlush(d);
        XDestroyImage(img);

        angle += 0.03;
        usleep(30000);
    }

    free(zbuf);
    XFreeGC(d, gc);
    XDestroyWindow(d, w);
    XCloseDisplay(d);
    return 0;
}
