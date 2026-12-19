// brightness.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xrandr.h>

int print_usage(char *prog, int ret) {
  FILE *out = ((ret)==EXIT_SUCCESS)? stdout : stderr;
  fprintf(out, "This utility can get and set brightness\n");
  fprintf(out, "Usage:\n");
  fprintf(out, "%s [get|set] <val>\n", prog);
  fprintf(out, "%s get\n", prog, (int)strlen(prog), "");
  fprintf(out, "%s set pct <value>\n", prog, (int)strlen(prog), "");
  return ret;
}

int main(int argc, char **argv) {
  Display *dpy = XOpenDisplay(NULL);
  if (!dpy) {
    fprintf(stderr, "Cannot open X display\n");
    return 1;
  }

  Window root = DefaultRootWindow(dpy);
  XRRScreenResources *res = XRRGetScreenResourcesCurrent(dpy, root);
  Atom backlight = XInternAtom(dpy, "Backlight", True);
  if (!res || backlight == None) {
    fprintf(stderr, "No RandR Backlight property found\n");
    return 1;
  }

  int brightness = -1;
  for (int i=1;i<argc;++i) {
    if (!strcmp(argv[i], "get"))
      break;
    else if (!strcmp(argv[i], "set")) {
      if (++i == argc)
        return print_usage(argv[0], EXIT_FAILURE);
      brightness = atoi(argv[i]);
    }
    else {
      return print_usage(argv[0], EXIT_FAILURE);
    }
  }

  int found = 0;
  printf("res->noutput = %d\n", res->noutput);
  for (int i = 0; i < res->noutput; ++i) {
    RROutput output = res->outputs[i];
    XRROutputInfo *oi = XRRGetOutputInfo(dpy, res, output);
    printf("oi=%s oi->connection==RR_Connected=%s\n",(oi)?"something":"null",(oi->connection==RR_Connected)?"true":"false");
    if (!oi || oi->connection != RR_Connected) {
      if (oi) {
        XRRFreeOutputInfo(oi);
      }
      continue;
    }

    Atom *props = NULL;
    int nprops = 0;
    props = XRRListOutputProperties(dpy, output, &nprops);
    int has_backlight = 0;
    for (int j = 0; j < nprops; ++j) {
      if (props[j] == backlight) has_backlight = 1;
    }
    printf("has_backlight = %d\n", has_backlight);

    if (props) {
      XFree(props);
    }
    if (!has_backlight) {
      XRRFreeOutputInfo(oi);
      continue;
    }

    XRRPropertyInfo *pi = XRRQueryOutputProperty(dpy, output, backlight);
    Atom actual_type;
    int actual_format;
    unsigned long nitems, bytes_after;
    unsigned char *data = NULL;

    if (!pi || XRRGetOutputProperty(dpy, output, backlight, 0, 4,
        False, False, AnyPropertyType, &actual_type, &actual_format,
        &nitems, &bytes_after, &data) != Success ||
      actual_format != 32 || nitems < 1) {
      fprintf(stderr, "Could not read Backlight property\n");
      return 1;
    }

    long min = pi->range && pi->num_values >= 2 ? pi->values[0] : 0;
    long max = pi->range && pi->num_values >= 2 ? pi->values[1] : 100;
    long current = *(long *)data;

    if (brightness < 0) {
      printf("%.0f%%\n", 100.0 * (current - min) / (max - min));
    }
    else {
      long value = min + (max - min) * brightness / 100;
      XRRChangeOutputProperty(dpy, output, backlight, XA_INTEGER,
                  32, PropModeReplace,
                  (unsigned char *)&value, 1);
      XFlush(dpy);
    }

    XFree(data);
    XFree(pi);
    XRRFreeOutputInfo(oi);
    found = 1;
    break; // first connected output with a Backlight property
  }

  if (!found) {
    printf("res->ncrtc = %d\n", res->ncrtc);
    for (int i=0;i<res->ncrtc;++i) {
      RRCrtc crtc = res->crtcs[i];
      XRRCrtcInfo *info = XRRGetCrtcInfo(dpy, res, crtc);
      if (info) {
        if (info->mode != None) {
          const int size = XRRGetCrtcGammaSize(dpy, crtc);
          if (size <= 0)
            continue;

          if (brightness < 1) {
            XRRCrtcGamma *g = XRRGetCrtcGamma(dpy, crtc);
            if (g && g->size > 0) {
              int pct = (int)(100.0f * g->red[g->size-1] / 65535.0 + 0.5);
              printf("CRTC %lu: brightness %d%%\n", (unsigned long)crtc, pct);
              XRRFreeGamma(g);
            }
          }
          else {
            XRRCrtcGamma *g = XRRAllocGamma(size);
            if (!g) {
              fprintf(stderr, "unable to alloc gamma ramp\n");
              continue;
            }
            for (int i=0;i<size;++i) {
              const unsigned short p = (unsigned short)(65535.0 * i / (size - 1));
              g->red[i] = (unsigned short)(p * brightness / 100.0);
              g->green[i] = (unsigned short)(p * brightness / 100.0);
              g->blue[i] = (unsigned short)(p * brightness / 100.0);
            }
            XRRSetCrtcGamma(dpy, crtc, g);
            XRRFreeGamma(g);
          }
        }
        XRRFreeCrtcInfo(info);
      }
    }
  }

  XRRFreeScreenResources(res);
  XCloseDisplay(dpy);
  return found ? EXIT_SUCCESS : EXIT_FAILURE;
}
