/*
 * mOS libSystem — declarações públicas e internas do Tk 8.5 do macOS (tk.h, tkDecls.h, tkPlatDecls.h,
 * tkIntXlibDecls.h, X11/(todos).h, tk-private/tkInt.h, tkIntDecls.h, tkIntPlatDecls.h do MacOSX.sdk), só tipos,
 * constantes e assinaturas, sem os comentários, para os arquivos tk_onda13*.c. Gerado com o pré-processador
 * (MAC_OSX_TK, sem USE_TK_STUBS); os tipos do Carbon já são void * no SDK.
 */
#ifndef MOS_TK_ONDA13_H
#define MOS_TK_ONDA13_H
#include "tcl_onda12.h"
#ifndef __WCHAR_TYPE__
#define __WCHAR_TYPE__ int
#endif
typedef __WCHAR_TYPE__ mos_tk13_wchar;
#define wchar_t mos_tk13_wchar
#define _TK 
#define TK_MAJOR_VERSION 8
#define TK_MINOR_VERSION 5
#define TK_RELEASE_LEVEL TCL_FINAL_RELEASE
#define TK_RELEASE_SERIAL 9
#define TK_VERSION "8.5"
#define TK_PATCH_LEVEL "8.5.9"
#define _XLIB_H_ 
#define XlibSpecificationRelease 5
#define X_H 
#define X_PROTOCOL 11
#define X_PROTOCOL_REVISION 0
#define Cursor XCursor
#define Region XRegion
typedef unsigned long XID;
typedef XID Window;
typedef XID Drawable;
typedef XID Font;
typedef XID Pixmap;
typedef XID XCursor;
typedef XID Colormap;
typedef XID GContext;
typedef XID KeySym;
typedef unsigned long Mask;
typedef unsigned long Atom;
typedef unsigned long VisualID;
typedef unsigned long Time;
typedef unsigned long KeyCode;
#define None 0L
#define ParentRelative 1L
#define CopyFromParent 0L
#define PointerWindow 0L
#define InputFocus 1L
#define PointerRoot 1L
#define AnyPropertyType 0L
#define AnyKey 0L
#define AnyButton 0L
#define AllTemporary 0L
#define CurrentTime 0L
#define NoSymbol 0L
#define NoEventMask 0L
#define KeyPressMask (1L<<0)
#define KeyReleaseMask (1L<<1)
#define ButtonPressMask (1L<<2)
#define ButtonReleaseMask (1L<<3)
#define EnterWindowMask (1L<<4)
#define LeaveWindowMask (1L<<5)
#define PointerMotionMask (1L<<6)
#define PointerMotionHintMask (1L<<7)
#define Button1MotionMask (1L<<8)
#define Button2MotionMask (1L<<9)
#define Button3MotionMask (1L<<10)
#define Button4MotionMask (1L<<11)
#define Button5MotionMask (1L<<12)
#define ButtonMotionMask (1L<<13)
#define KeymapStateMask (1L<<14)
#define ExposureMask (1L<<15)
#define VisibilityChangeMask (1L<<16)
#define StructureNotifyMask (1L<<17)
#define ResizeRedirectMask (1L<<18)
#define SubstructureNotifyMask (1L<<19)
#define SubstructureRedirectMask (1L<<20)
#define FocusChangeMask (1L<<21)
#define PropertyChangeMask (1L<<22)
#define ColormapChangeMask (1L<<23)
#define OwnerGrabButtonMask (1L<<24)
#define KeyPress 2
#define KeyRelease 3
#define ButtonPress 4
#define ButtonRelease 5
#define MotionNotify 6
#define EnterNotify 7
#define LeaveNotify 8
#define FocusIn 9
#define FocusOut 10
#define KeymapNotify 11
#define Expose 12
#define GraphicsExpose 13
#define NoExpose 14
#define VisibilityNotify 15
#define CreateNotify 16
#define DestroyNotify 17
#define UnmapNotify 18
#define MapNotify 19
#define MapRequest 20
#define ReparentNotify 21
#define ConfigureNotify 22
#define ConfigureRequest 23
#define GravityNotify 24
#define ResizeRequest 25
#define CirculateNotify 26
#define CirculateRequest 27
#define PropertyNotify 28
#define SelectionClear 29
#define SelectionRequest 30
#define SelectionNotify 31
#define ColormapNotify 32
#define ClientMessage 33
#define MappingNotify 34
#define LASTEvent 35
#define ShiftMask (1<<0)
#define LockMask (1<<1)
#define ControlMask (1<<2)
#define Mod1Mask (1<<3)
#define Mod2Mask (1<<4)
#define Mod3Mask (1<<5)
#define Mod4Mask (1<<6)
#define Mod5Mask (1<<7)
#define ShiftMapIndex 0
#define LockMapIndex 1
#define ControlMapIndex 2
#define Mod1MapIndex 3
#define Mod2MapIndex 4
#define Mod3MapIndex 5
#define Mod4MapIndex 6
#define Mod5MapIndex 7
#define Button1Mask (1<<8)
#define Button2Mask (1<<9)
#define Button3Mask (1<<10)
#define Button4Mask (1<<11)
#define Button5Mask (1<<12)
#define AnyModifier (1<<15)
#define Button1 1
#define Button2 2
#define Button3 3
#define Button4 4
#define Button5 5
#define NotifyNormal 0
#define NotifyGrab 1
#define NotifyUngrab 2
#define NotifyWhileGrabbed 3
#define NotifyHint 1
#define NotifyAncestor 0
#define NotifyVirtual 1
#define NotifyInferior 2
#define NotifyNonlinear 3
#define NotifyNonlinearVirtual 4
#define NotifyPointer 5
#define NotifyPointerRoot 6
#define NotifyDetailNone 7
#define VisibilityUnobscured 0
#define VisibilityPartiallyObscured 1
#define VisibilityFullyObscured 2
#define PlaceOnTop 0
#define PlaceOnBottom 1
#define FamilyInternet 0
#define FamilyDECnet 1
#define FamilyChaos 2
#define PropertyNewValue 0
#define PropertyDelete 1
#define ColormapUninstalled 0
#define ColormapInstalled 1
#define GrabModeSync 0
#define GrabModeAsync 1
#define GrabSuccess 0
#define AlreadyGrabbed 1
#define GrabInvalidTime 2
#define GrabNotViewable 3
#define GrabFrozen 4
#define AsyncPointer 0
#define SyncPointer 1
#define ReplayPointer 2
#define AsyncKeyboard 3
#define SyncKeyboard 4
#define ReplayKeyboard 5
#define AsyncBoth 6
#define SyncBoth 7
#define RevertToNone (int)None
#define RevertToPointerRoot (int)PointerRoot
#define RevertToParent 2
#define Success 0
#define BadRequest 1
#define BadValue 2
#define BadWindow 3
#define BadPixmap 4
#define BadAtom 5
#define BadCursor 6
#define BadFont 7
#define BadMatch 8
#define BadDrawable 9
#define BadAccess 10
#define BadAlloc 11
#define BadColor 12
#define BadGC 13
#define BadIDChoice 14
#define BadName 15
#define BadLength 16
#define BadImplementation 17
#define FirstExtensionError 128
#define LastExtensionError 255
#define InputOutput 1
#define InputOnly 2
#define CWBackPixmap (1L<<0)
#define CWBackPixel (1L<<1)
#define CWBorderPixmap (1L<<2)
#define CWBorderPixel (1L<<3)
#define CWBitGravity (1L<<4)
#define CWWinGravity (1L<<5)
#define CWBackingStore (1L<<6)
#define CWBackingPlanes (1L<<7)
#define CWBackingPixel (1L<<8)
#define CWOverrideRedirect (1L<<9)
#define CWSaveUnder (1L<<10)
#define CWEventMask (1L<<11)
#define CWDontPropagate (1L<<12)
#define CWColormap (1L<<13)
#define CWCursor (1L<<14)
#define CWX (1<<0)
#define CWY (1<<1)
#define CWWidth (1<<2)
#define CWHeight (1<<3)
#define CWBorderWidth (1<<4)
#define CWSibling (1<<5)
#define CWStackMode (1<<6)
#define ForgetGravity 0
#define NorthWestGravity 1
#define NorthGravity 2
#define NorthEastGravity 3
#define WestGravity 4
#define CenterGravity 5
#define EastGravity 6
#define SouthWestGravity 7
#define SouthGravity 8
#define SouthEastGravity 9
#define StaticGravity 10
#define UnmapGravity 0
#define NotUseful 0
#define WhenMapped 1
#define Always 2
#define IsUnmapped 0
#define IsUnviewable 1
#define IsViewable 2
#define SetModeInsert 0
#define SetModeDelete 1
#define DestroyAll 0
#define RetainPermanent 1
#define RetainTemporary 2
#define Above 0
#define Below 1
#define TopIf 2
#define BottomIf 3
#define Opposite 4
#define RaiseLowest 0
#define LowerHighest 1
#define PropModeReplace 0
#define PropModePrepend 1
#define PropModeAppend 2
#define GXclear 0x0
#define GXand 0x1
#define GXandReverse 0x2
#define GXcopy 0x3
#define GXandInverted 0x4
#define GXnoop 0x5
#define GXxor 0x6
#define GXor 0x7
#define GXnor 0x8
#define GXequiv 0x9
#define GXinvert 0xa
#define GXorReverse 0xb
#define GXcopyInverted 0xc
#define GXorInverted 0xd
#define GXnand 0xe
#define GXset 0xf
#define LineSolid 0
#define LineOnOffDash 1
#define LineDoubleDash 2
#define CapNotLast 0
#define CapButt 1
#define CapRound 2
#define CapProjecting 3
#define JoinMiter 0
#define JoinRound 1
#define JoinBevel 2
#define FillSolid 0
#define FillTiled 1
#define FillStippled 2
#define FillOpaqueStippled 3
#define EvenOddRule 0
#define WindingRule 1
#define ClipByChildren 0
#define IncludeInferiors 1
#define Unsorted 0
#define YSorted 1
#define YXSorted 2
#define YXBanded 3
#define CoordModeOrigin 0
#define CoordModePrevious 1
#define Complex 0
#define Nonconvex 1
#define Convex 2
#define ArcChord 0
#define ArcPieSlice 1
#define GCFunction (1L<<0)
#define GCPlaneMask (1L<<1)
#define GCForeground (1L<<2)
#define GCBackground (1L<<3)
#define GCLineWidth (1L<<4)
#define GCLineStyle (1L<<5)
#define GCCapStyle (1L<<6)
#define GCJoinStyle (1L<<7)
#define GCFillStyle (1L<<8)
#define GCFillRule (1L<<9)
#define GCTile (1L<<10)
#define GCStipple (1L<<11)
#define GCTileStipXOrigin (1L<<12)
#define GCTileStipYOrigin (1L<<13)
#define GCFont (1L<<14)
#define GCSubwindowMode (1L<<15)
#define GCGraphicsExposures (1L<<16)
#define GCClipXOrigin (1L<<17)
#define GCClipYOrigin (1L<<18)
#define GCClipMask (1L<<19)
#define GCDashOffset (1L<<20)
#define GCDashList (1L<<21)
#define GCArcMode (1L<<22)
#define GCLastBit 22
#define FontLeftToRight 0
#define FontRightToLeft 1
#define FontChange 255
#define XYBitmap 0
#define XYPixmap 1
#define ZPixmap 2
#define AllocNone 0
#define AllocAll 1
#define DoRed (1<<0)
#define DoGreen (1<<1)
#define DoBlue (1<<2)
#define CursorShape 0
#define TileShape 1
#define StippleShape 2
#define AutoRepeatModeOff 0
#define AutoRepeatModeOn 1
#define AutoRepeatModeDefault 2
#define LedModeOff 0
#define LedModeOn 1
#define KBKeyClickPercent (1L<<0)
#define KBBellPercent (1L<<1)
#define KBBellPitch (1L<<2)
#define KBBellDuration (1L<<3)
#define KBLed (1L<<4)
#define KBLedMode (1L<<5)
#define KBKey (1L<<6)
#define KBAutoRepeatMode (1L<<7)
#define MappingSuccess 0
#define MappingBusy 1
#define MappingFailed 2
#define MappingModifier 0
#define MappingKeyboard 1
#define MappingPointer 2
#define DontPreferBlanking 0
#define PreferBlanking 1
#define DefaultBlanking 2
#define DisableScreenSaver 0
#define DisableScreenInterval 0
#define DontAllowExposures 0
#define AllowExposures 1
#define DefaultExposures 2
#define ScreenSaverReset 0
#define ScreenSaverActive 1
#define HostInsert 0
#define HostDelete 1
#define EnableAccess 1
#define DisableAccess 0
#define StaticGray 0
#define GrayScale 1
#define StaticColor 2
#define PseudoColor 3
#define TrueColor 4
#define DirectColor 5
#define LSBFirst 0
#define MSBFirst 1
#undef Cursor
#undef Region
#define Cursor XCursor
#define Region XRegion
#define _XFUNCPROTO_H_ 
#define NeedFunctionPrototypes 1
#define NeedVarargsPrototypes 0
#define NeedNestedPrototypes 1
#define _Xconst const
#define NeedWidePrototypes 1
#define _XFUNCPROTOBEGIN 
#define _XFUNCPROTOEND 
typedef char *XPointer;
#define Bool int
#define Status int
#define True 1
#define False 0
#define QueuedAlready 0
#define QueuedAfterReading 1
#define QueuedAfterFlush 2
#define ConnectionNumber(dpy) ((dpy)->fd)
#define RootWindow(dpy,scr) (((dpy)->screens[(scr)]).root)
#define DefaultScreen(dpy) ((dpy)->default_screen)
#define DefaultRootWindow(dpy) (((dpy)->screens[(dpy)->default_screen]).root)
#define DefaultVisual(dpy,scr) (((dpy)->screens[(scr)]).root_visual)
#define DefaultGC(dpy,scr) (((dpy)->screens[(scr)]).default_gc)
#define BlackPixel(dpy,scr) (((dpy)->screens[(scr)]).black_pixel)
#define WhitePixel(dpy,scr) (((dpy)->screens[(scr)]).white_pixel)
#define AllPlanes ((unsigned long)~0L)
#define QLength(dpy) ((dpy)->qlen)
#define DisplayWidth(dpy,scr) (((dpy)->screens[(scr)]).width)
#define DisplayHeight(dpy,scr) (((dpy)->screens[(scr)]).height)
#define DisplayWidthMM(dpy,scr) (((dpy)->screens[(scr)]).mwidth)
#define DisplayHeightMM(dpy,scr) (((dpy)->screens[(scr)]).mheight)
#define DisplayPlanes(dpy,scr) (((dpy)->screens[(scr)]).root_depth)
#define DisplayCells(dpy,scr) (DefaultVisual((dpy), (scr))->map_entries)
#define ScreenCount(dpy) ((dpy)->nscreens)
#define ServerVendor(dpy) ((dpy)->vendor)
#define ProtocolVersion(dpy) ((dpy)->proto_major_version)
#define ProtocolRevision(dpy) ((dpy)->proto_minor_version)
#define VendorRelease(dpy) ((dpy)->release)
#define DisplayString(dpy) ((dpy)->display_name)
#define DefaultDepth(dpy,scr) (((dpy)->screens[(scr)]).root_depth)
#define DefaultColormap(dpy,scr) (((dpy)->screens[(scr)]).cmap)
#define BitmapUnit(dpy) ((dpy)->bitmap_unit)
#define BitmapBitOrder(dpy) ((dpy)->bitmap_bit_order)
#define BitmapPad(dpy) ((dpy)->bitmap_pad)
#define ImageByteOrder(dpy) ((dpy)->byte_order)
#define NextRequest(dpy) ((dpy)->request + 1)
#define LastKnownRequestProcessed(dpy) ((dpy)->request)
#define ScreenOfDisplay(dpy,scr) (&((dpy)->screens[(scr)]))
#define DefaultScreenOfDisplay(dpy) (&((dpy)->screens[(dpy)->default_screen]))
#define DisplayOfScreen(s) ((s)->display)
#define RootWindowOfScreen(s) ((s)->root)
#define BlackPixelOfScreen(s) ((s)->black_pixel)
#define WhitePixelOfScreen(s) ((s)->white_pixel)
#define DefaultColormapOfScreen(s) ((s)->cmap)
#define DefaultDepthOfScreen(s) ((s)->root_depth)
#define DefaultGCOfScreen(s) ((s)->default_gc)
#define DefaultVisualOfScreen(s) ((s)->root_visual)
#define WidthOfScreen(s) ((s)->width)
#define HeightOfScreen(s) ((s)->height)
#define WidthMMOfScreen(s) ((s)->mwidth)
#define HeightMMOfScreen(s) ((s)->mheight)
#define PlanesOfScreen(s) ((s)->root_depth)
#define CellsOfScreen(s) (DefaultVisualOfScreen((s))->map_entries)
#define MinCmapsOfScreen(s) ((s)->min_maps)
#define MaxCmapsOfScreen(s) ((s)->max_maps)
#define DoesSaveUnders(s) ((s)->save_unders)
#define DoesBackingStore(s) ((s)->backing_store)
#define EventMaskOfScreen(s) ((s)->root_input_mask)
typedef struct _XExtData {
 int number;
 struct _XExtData *next;
 int (*free_private)();
 XPointer private_data;
} XExtData;
typedef struct {
 int extension;
 int major_opcode;
 int first_event;
 int first_error;
} XExtCodes;
typedef struct {
    int depth;
    int bits_per_pixel;
    int scanline_pad;
} XPixmapFormatValues;
typedef struct {
 int function;
 unsigned long plane_mask;
 unsigned long foreground;
 unsigned long background;
 int line_width;
 int line_style;
 int cap_style;
 int join_style;
 int fill_style;
 int fill_rule;
 int arc_mode;
 Pixmap tile;
 Pixmap stipple;
 int ts_x_origin;
 int ts_y_origin;
        Font font;
 int subwindow_mode;
 int graphics_exposures;
 int clip_x_origin;
 int clip_y_origin;
 Pixmap clip_mask;
 int dash_offset;
 char dashes;
} XGCValues;
typedef XGCValues *GC;
typedef struct {
 XExtData *ext_data;
 VisualID visualid;
 int class;
 unsigned long red_mask, green_mask, blue_mask;
 int bits_per_rgb;
 int map_entries;
} Visual;
typedef struct {
 int depth;
 int nvisuals;
 Visual *visuals;
} Depth;
typedef struct {
 XExtData *ext_data;
 struct _XDisplay *display;
 Window root;
 int width, height;
 int mwidth, mheight;
 int ndepths;
 Depth *depths;
 int root_depth;
 Visual *root_visual;
 GC default_gc;
 Colormap cmap;
 unsigned long white_pixel;
 unsigned long black_pixel;
 int max_maps, min_maps;
 int backing_store;
 int save_unders;
 long root_input_mask;
} Screen;
typedef struct {
 XExtData *ext_data;
 int depth;
 int bits_per_pixel;
 int scanline_pad;
} ScreenFormat;
typedef struct {
    Pixmap background_pixmap;
    unsigned long background_pixel;
    Pixmap border_pixmap;
    unsigned long border_pixel;
    int bit_gravity;
    int win_gravity;
    int backing_store;
    unsigned long backing_planes;
    unsigned long backing_pixel;
    int save_under;
    long event_mask;
    long do_not_propagate_mask;
    int override_redirect;
    Colormap colormap;
    XCursor cursor;
} XSetWindowAttributes;
typedef struct {
    int x, y;
    int width, height;
    int border_width;
    int depth;
    Visual *visual;
    Window root;
    int class;
    int bit_gravity;
    int win_gravity;
    int backing_store;
    unsigned long backing_planes;
    unsigned long backing_pixel;
    int save_under;
    Colormap colormap;
    int map_installed;
    int map_state;
    long all_event_masks;
    long your_event_mask;
    long do_not_propagate_mask;
    int override_redirect;
    Screen *screen;
} XWindowAttributes;
typedef struct {
 int family;
 int length;
 char *address;
} XHostAddress;
typedef struct _XImage {
    int width, height;
    int xoffset;
    int format;
    char *data;
    int byte_order;
    int bitmap_unit;
    int bitmap_bit_order;
    int bitmap_pad;
    int depth;
    int bytes_per_line;
    int bits_per_pixel;
    unsigned long red_mask;
    unsigned long green_mask;
    unsigned long blue_mask;
    XPointer obdata;
    struct funcs {
 struct _XImage *(*create_image)();
 int (*destroy_image) (struct _XImage *);
 unsigned long (*get_pixel) (struct _XImage *, int, int);
 int (*put_pixel) (struct _XImage *, int, int, unsigned long);
 struct _XImage *(*sub_image)(struct _XImage *, int, int, unsigned int, unsigned int);
 int (*add_pixel) (struct _XImage *, long);
 } f;
} XImage;
typedef struct {
    int x, y;
    int width, height;
    int border_width;
    Window sibling;
    int stack_mode;
} XWindowChanges;
typedef struct {
 unsigned long pixel;
 unsigned short red, green, blue;
 char flags;
 char pad;
} XColor;
typedef struct {
    short x1, y1, x2, y2;
} XSegment;
typedef struct {
    short x, y;
} XPoint;
typedef struct {
    short x, y;
    unsigned short width, height;
} XRectangle;
typedef struct {
    short x, y;
    unsigned short width, height;
    short angle1, angle2;
} XArc;
typedef struct {
        int key_click_percent;
        int bell_percent;
        int bell_pitch;
        int bell_duration;
        int led;
        int led_mode;
        int key;
        int auto_repeat_mode;
} XKeyboardControl;
typedef struct {
        int key_click_percent;
 int bell_percent;
 unsigned int bell_pitch, bell_duration;
 unsigned long led_mask;
 int global_auto_repeat;
 char auto_repeats[32];
} XKeyboardState;
typedef struct {
        Time time;
 short x, y;
} XTimeCoord;
typedef struct {
  int max_keypermod;
  KeyCode *modifiermap;
} XModifierKeymap;
typedef struct _XDisplay {
 XExtData *ext_data;
 struct _XFreeFuncs *free_funcs;
 int fd;
 int conn_checker;
 int proto_major_version;
 int proto_minor_version;
 char *vendor;
        XID resource_base;
 XID resource_mask;
 XID resource_id;
 int resource_shift;
 XID (*resource_alloc)();
 int byte_order;
 int bitmap_unit;
 int bitmap_pad;
 int bitmap_bit_order;
 int nformats;
 ScreenFormat *pixmap_format;
 int vnumber;
 int release;
 struct _XSQEvent *head, *tail;
 int qlen;
 unsigned long request;
 char *last_req;
 char *buffer;
 char *bufptr;
 char *bufmax;
 unsigned max_request_size;
 struct _XrmHashBucketRec *db;
 int (*synchandler)();
 char *display_name;
 int default_screen;
 int nscreens;
 Screen *screens;
 unsigned long motion_buffer;
 unsigned long flags;
 int min_keycode;
 int max_keycode;
 KeySym *keysyms;
 XModifierKeymap *modifiermap;
 int keysyms_per_keycode;
 char *xdefaults;
 char *scratch_buffer;
 unsigned long scratch_length;
 int ext_number;
 struct _XExten *ext_procs;
 int (*event_vec[128])();
 int (*wire_vec[128])();
 KeySym lock_meaning;
 struct _XLockInfo *lock;
 struct _XInternalAsync *async_handlers;
 unsigned long bigreq_size;
 struct _XLockPtrs *lock_fns;
 struct _XKeytrans *key_bindings;
 Font cursor_font;
 struct _XDisplayAtoms *atoms;
 unsigned int mode_switch;
 struct _XContextDB *context_db;
 int (**error_vec)();
 struct {
    XPointer defaultCCCs;
    XPointer clientCmaps;
    XPointer perVisualIntensityMaps;
 } cms;
 struct _XIMFilter *im_filters;
 struct _XSQEvent *qfree;
 unsigned long next_event_serial_num;
 int (*savedsynchandler)();
} Display;
#undef _XEVENT_
#define XMaxTransChars 4
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Window root;
 Window subwindow;
 Time time;
 int x, y;
 int x_root, y_root;
 unsigned int state;
 unsigned int keycode;
 int same_screen;
        char trans_chars[4];
 int nbytes;
} XKeyEvent;
typedef XKeyEvent XKeyPressedEvent;
typedef XKeyEvent XKeyReleasedEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Window root;
 Window subwindow;
 Time time;
 int x, y;
 int x_root, y_root;
 unsigned int state;
 unsigned int button;
 int same_screen;
} XButtonEvent;
typedef XButtonEvent XButtonPressedEvent;
typedef XButtonEvent XButtonReleasedEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Window root;
 Window subwindow;
 Time time;
 int x, y;
 int x_root, y_root;
 unsigned int state;
 char is_hint;
 int same_screen;
} XMotionEvent;
typedef XMotionEvent XPointerMovedEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Window root;
 Window subwindow;
 Time time;
 int x, y;
 int x_root, y_root;
 int mode;
 int detail;
 int same_screen;
 int focus;
 unsigned int state;
} XCrossingEvent;
typedef XCrossingEvent XEnterWindowEvent;
typedef XCrossingEvent XLeaveWindowEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 int mode;
 int detail;
} XFocusChangeEvent;
typedef XFocusChangeEvent XFocusInEvent;
typedef XFocusChangeEvent XFocusOutEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 char key_vector[32];
} XKeymapEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 int x, y;
 int width, height;
 int count;
} XExposeEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Drawable drawable;
 int x, y;
 int width, height;
 int count;
 int major_code;
 int minor_code;
} XGraphicsExposeEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Drawable drawable;
 int major_code;
 int minor_code;
} XNoExposeEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 int state;
} XVisibilityEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window parent;
 Window window;
 int x, y;
 int width, height;
 int border_width;
 int override_redirect;
} XCreateWindowEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
} XDestroyWindowEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 int from_configure;
} XUnmapEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 int override_redirect;
} XMapEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window parent;
 Window window;
} XMapRequestEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 Window parent;
 int x, y;
 int override_redirect;
} XReparentEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 int x, y;
 int width, height;
 int border_width;
 Window above;
 int override_redirect;
} XConfigureEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 int x, y;
} XGravityEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 int width, height;
} XResizeRequestEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window parent;
 Window window;
 int x, y;
 int width, height;
 int border_width;
 Window above;
 int detail;
 unsigned long value_mask;
} XConfigureRequestEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window event;
 Window window;
 int place;
} XCirculateEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window parent;
 Window window;
 int place;
} XCirculateRequestEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Atom atom;
 Time time;
 int state;
} XPropertyEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Atom selection;
 Time time;
} XSelectionClearEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window owner;
 Window requestor;
 Atom selection;
 Atom target;
 Atom property;
 Time time;
} XSelectionRequestEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window requestor;
 Atom selection;
 Atom target;
 Atom property;
 Time time;
} XSelectionEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Colormap colormap;
 int new;
 int state;
} XColormapEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 Atom message_type;
 int format;
 union {
  char b[20];
  short s[10];
  long l[5];
  } data;
} XClientMessageEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
 int request;
 int first_keycode;
 int count;
} XMappingEvent;
typedef struct {
 int type;
 Display *display;
 XID resourceid;
 unsigned long serial;
 unsigned char error_code;
 unsigned char request_code;
 unsigned char minor_code;
} XErrorEvent;
typedef struct {
 int type;
 unsigned long serial;
 int send_event;
 Display *display;
 Window window;
} XAnyEvent;
typedef union _XEvent {
        int type;
 XAnyEvent xany;
 XKeyEvent xkey;
 XButtonEvent xbutton;
 XMotionEvent xmotion;
 XCrossingEvent xcrossing;
 XFocusChangeEvent xfocus;
 XExposeEvent xexpose;
 XGraphicsExposeEvent xgraphicsexpose;
 XNoExposeEvent xnoexpose;
 XVisibilityEvent xvisibility;
 XCreateWindowEvent xcreatewindow;
 XDestroyWindowEvent xdestroywindow;
 XUnmapEvent xunmap;
 XMapEvent xmap;
 XMapRequestEvent xmaprequest;
 XReparentEvent xreparent;
 XConfigureEvent xconfigure;
 XGravityEvent xgravity;
 XResizeRequestEvent xresizerequest;
 XConfigureRequestEvent xconfigurerequest;
 XCirculateEvent xcirculate;
 XCirculateRequestEvent xcirculaterequest;
 XPropertyEvent xproperty;
 XSelectionClearEvent xselectionclear;
 XSelectionRequestEvent xselectionrequest;
 XSelectionEvent xselection;
 XColormapEvent xcolormap;
 XClientMessageEvent xclient;
 XMappingEvent xmapping;
 XErrorEvent xerror;
 XKeymapEvent xkeymap;
 long pad[24];
} XEvent;
#define XAllocID(dpy) ((*(dpy)->resource_alloc)((dpy)))
typedef struct {
    short lbearing;
    short rbearing;
    short width;
    short ascent;
    short descent;
    unsigned short attributes;
} XCharStruct;
typedef struct {
    Atom name;
    unsigned long card32;
} XFontProp;
typedef struct {
    XExtData *ext_data;
    Font fid;
    unsigned direction;
    unsigned min_char_or_byte2;
    unsigned max_char_or_byte2;
    unsigned min_byte1;
    unsigned max_byte1;
    int all_chars_exist;
    unsigned default_char;
    int n_properties;
    XFontProp *properties;
    XCharStruct min_bounds;
    XCharStruct max_bounds;
    XCharStruct *per_char;
    int ascent;
    int descent;
} XFontStruct;
typedef struct {
    char *chars;
    int nchars;
    int delta;
    Font font;
} XTextItem;
typedef struct {
    unsigned char byte1;
    unsigned char byte2;
} XChar2b;
typedef struct {
    XChar2b *chars;
    int nchars;
    int delta;
    Font font;
} XTextItem16;
typedef union { Display *display;
  GC gc;
  Visual *visual;
  Screen *screen;
  ScreenFormat *pixmap_format;
  XFontStruct *font; } XEDataObject;
typedef struct {
    XRectangle max_ink_extent;
    XRectangle max_logical_extent;
} XFontSetExtents;
typedef struct _XFontSet *XFontSet;
typedef struct {
    char *chars;
    int nchars;
    int delta;
    XFontSet font_set;
} XmbTextItem;
typedef struct {
    wchar_t *chars;
    int nchars;
    int delta;
    XFontSet font_set;
} XwcTextItem;
typedef void (*XIMProc)();
typedef struct _XIM *XIM;
typedef struct _XIC *XIC;
typedef unsigned long XIMStyle;
typedef struct {
    unsigned short count_styles;
    XIMStyle *supported_styles;
} XIMStyles;
#define XIMPreeditArea 0x0001L
#define XIMPreeditCallbacks 0x0002L
#define XIMPreeditPosition 0x0004L
#define XIMPreeditNothing 0x0008L
#define XIMPreeditNone 0x0010L
#define XIMStatusArea 0x0100L
#define XIMStatusCallbacks 0x0200L
#define XIMStatusNothing 0x0400L
#define XIMStatusNone 0x0800L
#define XNVaNestedList "XNVaNestedList"
#define XNClientWindow "clientWindow"
#define XNInputStyle "inputStyle"
#define XNFocusWindow "focusWindow"
#define XNResourceName "resourceName"
#define XNResourceClass "resourceClass"
#define XNGeometryCallback "geometryCallback"
#define XNFilterEvents "filterEvents"
#define XNPreeditStartCallback "preeditStartCallback"
#define XNPreeditDoneCallback "preeditDoneCallback"
#define XNPreeditDrawCallback "preeditDrawCallback"
#define XNPreeditCaretCallback "preeditCaretCallback"
#define XNPreeditAttributes "preeditAttributes"
#define XNStatusStartCallback "statusStartCallback"
#define XNStatusDoneCallback "statusDoneCallback"
#define XNStatusDrawCallback "statusDrawCallback"
#define XNStatusAttributes "statusAttributes"
#define XNArea "area"
#define XNAreaNeeded "areaNeeded"
#define XNSpotLocation "spotLocation"
#define XNColormap "colorMap"
#define XNStdColormap "stdColorMap"
#define XNForeground "foreground"
#define XNBackground "background"
#define XNBackgroundPixmap "backgroundPixmap"
#define XNFontSet "fontSet"
#define XNLineSpace "lineSpace"
#define XNCursor "cursor"
#define XBufferOverflow -1
#define XLookupNone 1
#define XLookupChars 2
#define XLookupKeySym 3
#define XLookupBoth 4
typedef void *XVaNestedList;
typedef struct {
    XPointer client_data;
    XIMProc callback;
} XIMCallback;
typedef unsigned long XIMFeedback;
#define XIMReverse 1
#define XIMUnderline (1<<1)
#define XIMHighlight (1<<2)
#define XIMPrimary (1<<5)
#define XIMSecondary (1<<6)
#define XIMTertiary (1<<7)
typedef struct _XIMText {
    unsigned short length;
    XIMFeedback *feedback;
    int encoding_is_wchar;
    union {
 char *multi_byte;
 wchar_t *wide_char;
    } string;
} XIMText;
typedef struct _XIMPreeditDrawCallbackStruct {
    int caret;
    int chg_first;
    int chg_length;
    XIMText *text;
} XIMPreeditDrawCallbackStruct;
typedef enum {
    XIMForwardChar, XIMBackwardChar,
    XIMForwardWord, XIMBackwardWord,
    XIMCaretUp, XIMCaretDown,
    XIMNextLine, XIMPreviousLine,
    XIMLineStart, XIMLineEnd,
    XIMAbsolutePosition,
    XIMDontChange
} XIMCaretDirection;
typedef enum {
    XIMIsInvisible,
    XIMIsPrimary,
    XIMIsSecondary
} XIMCaretStyle;
typedef struct _XIMPreeditCaretCallbackStruct {
    int position;
    XIMCaretDirection direction;
    XIMCaretStyle style;
} XIMPreeditCaretCallbackStruct;
typedef enum {
    XIMTextType,
    XIMBitmapType
} XIMStatusDataType;
typedef struct _XIMStatusDrawCallbackStruct {
    XIMStatusDataType type;
    union {
 XIMText *text;
 Pixmap bitmap;
    } data;
} XIMStatusDrawCallbackStruct;
typedef int (*XErrorHandler) (
    Display* ,
    XErrorEvent*
);
#define _TKINTXLIBDECLS 
#define _XUTIL_H_ 
#define Region XRegion
#define NoValue 0x0000
#define XValue 0x0001
#define YValue 0x0002
#define WidthValue 0x0004
#define HeightValue 0x0008
#define AllValues 0x000F
#define XNegative 0x0010
#define YNegative 0x0020
typedef struct {
     long flags;
 int x, y;
 int width, height;
 int min_width, min_height;
 int max_width, max_height;
     int width_inc, height_inc;
 struct {
  int x;
  int y;
 } min_aspect, max_aspect;
 int base_width, base_height;
 int win_gravity;
} XSizeHints;
#define USPosition (1L << 0)
#define USSize (1L << 1)
#define PPosition (1L << 2)
#define PSize (1L << 3)
#define PMinSize (1L << 4)
#define PMaxSize (1L << 5)
#define PResizeInc (1L << 6)
#define PAspect (1L << 7)
#define PBaseSize (1L << 8)
#define PWinGravity (1L << 9)
#define PAllHints (PPosition|PSize|PMinSize|PMaxSize|PResizeInc|PAspect)
typedef struct {
 long flags;
 int input;
 int initial_state;
 Pixmap icon_pixmap;
 Window icon_window;
 int icon_x, icon_y;
 Pixmap icon_mask;
 XID window_group;
} XWMHints;
#define InputHint (1L << 0)
#define StateHint (1L << 1)
#define IconPixmapHint (1L << 2)
#define IconWindowHint (1L << 3)
#define IconPositionHint (1L << 4)
#define IconMaskHint (1L << 5)
#define WindowGroupHint (1L << 6)
#define AllHints (InputHint|StateHint|IconPixmapHint|IconWindowHint| IconPositionHint|IconMaskHint|WindowGroupHint)
#define WithdrawnState 0
#define NormalState 1
#define IconicState 3
#define DontCareState 0
#define ZoomState 2
#define InactiveState 4
typedef struct {
    unsigned char *value;
    Atom encoding;
    int format;
    unsigned long nitems;
} XTextProperty;
#define XNoMemory -1
#define XLocaleNotSupported -2
#define XConverterNotFound -3
typedef enum {
    XStringStyle,
    XCompoundTextStyle,
    XTextStyle,
    XStdICCTextStyle
} XICCEncodingStyle;
typedef struct {
 int min_width, min_height;
 int max_width, max_height;
 int width_inc, height_inc;
} XIconSize;
typedef struct {
 char *res_name;
 char *res_class;
} XClassHint;
#define XDestroyImage(ximage) ((*((ximage)->f.destroy_image))((ximage)))
#define XGetPixel(ximage,x,y) ((*((ximage)->f.get_pixel))((ximage), (x), (y)))
#define XPutPixel(ximage,x,y,pixel) ((*((ximage)->f.put_pixel))((ximage), (x), (y), (pixel)))
#define XSubImage(ximage,x,y,width,height) ((*((ximage)->f.sub_image))((ximage), (x), (y), (width), (height)))
#define XAddPixel(ximage,value) ((*((ximage)->f.add_pixel))((ximage), (value)))
typedef struct _XComposeStatus {
    XPointer compose_ptr;
    int chars_matched;
} XComposeStatus;
#define IsKeypadKey(keysym) (((unsigned)(keysym) >= XK_KP_Space) && ((unsigned)(keysym) <= XK_KP_Equal))
#define IsCursorKey(keysym) (((unsigned)(keysym) >= XK_Home) && ((unsigned)(keysym) < XK_Select))
#define IsPFKey(keysym) (((unsigned)(keysym) >= XK_KP_F1) && ((unsigned)(keysym) <= XK_KP_F4))
#define IsFunctionKey(keysym) (((unsigned)(keysym) >= XK_F1) && ((unsigned)(keysym) <= XK_F35))
#define IsMiscFunctionKey(keysym) (((unsigned)(keysym) >= XK_Select) && ((unsigned)(keysym) <= XK_Break))
#define IsModifierKey(keysym) ((((unsigned)(keysym) >= XK_Shift_L) && ((unsigned)(keysym) <= XK_Hyper_R)) || ((unsigned)(keysym) == XK_Mode_switch) || ((unsigned)(keysym) == XK_Num_Lock))
typedef struct _XRegion *XRegion;
#define RectangleOut 0
#define RectangleIn 1
#define RectanglePart 2
typedef struct {
  Visual *visual;
  VisualID visualid;
  int screen;
  int depth;
  int class;
  unsigned long red_mask;
  unsigned long green_mask;
  unsigned long blue_mask;
  int colormap_size;
  int bits_per_rgb;
} XVisualInfo;
#define VisualNoMask 0x0
#define VisualIDMask 0x1
#define VisualScreenMask 0x2
#define VisualDepthMask 0x4
#define VisualClassMask 0x8
#define VisualRedMaskMask 0x10
#define VisualGreenMaskMask 0x20
#define VisualBlueMaskMask 0x40
#define VisualColormapSizeMask 0x80
#define VisualBitsPerRGBMask 0x100
#define VisualAllMask 0x1FF
typedef struct {
 Colormap colormap;
 unsigned long red_max;
 unsigned long red_mult;
 unsigned long green_max;
 unsigned long green_mult;
 unsigned long blue_max;
 unsigned long blue_mult;
 unsigned long base_pixel;
 VisualID visualid;
 XID killid;
} XStandardColormap;
#define ReleaseByFreeingColormap ((XID) 1L)
#define BitmapSuccess 0
#define BitmapOpenFailed 1
#define BitmapFileInvalid 2
#define BitmapNoMemory 3
#define XCSUCCESS 0
#define XCNOMEM 1
#define XCNOENT 2
typedef int XContext;
#define XUniqueContext() ((XContext) XrmUniqueQuark())
#define XStringToContext(string) ((XContext) XrmStringToQuark(string))
extern XClassHint *XAllocClassHint (
    void
);
extern XIconSize *XAllocIconSize (
    void
);
extern XSizeHints *XAllocSizeHints (
    void
);
extern XStandardColormap *XAllocStandardColormap (
    void
);
extern XWMHints *XAllocWMHints (
    void
);
extern void XClipBox(
    XRegion ,
    XRectangle*
);
extern XRegion XCreateRegion(
    void
);
extern char *XDefaultString(
    void
);
extern int XDeleteContext(
    Display* ,
    XID ,
    XContext
);
extern void XDestroyRegion(
    XRegion
);
extern void XEmptyRegion(
    XRegion
);
extern void XEqualRegion(
    XRegion ,
    XRegion
);
extern int XFindContext(
    Display* ,
    XID ,
    XContext ,
    XPointer*
);
extern int XGetClassHint(
    Display* ,
    Window ,
    XClassHint*
);
extern int XGetIconSizes(
    Display* ,
    Window ,
    XIconSize** ,
    int*
);
extern int XGetNormalHints(
    Display* ,
    Window ,
    XSizeHints*
);
extern int XGetRGBColormaps(
    Display* ,
    Window ,
    XStandardColormap** ,
    int* ,
    Atom
);
extern int XGetSizeHints(
    Display* ,
    Window ,
    XSizeHints* ,
    Atom
);
extern int XGetStandardColormap(
    Display* ,
    Window ,
    XStandardColormap* ,
    Atom
);
extern int XGetTextProperty(
    Display* ,
    Window ,
    XTextProperty* ,
    Atom
);
extern int XGetWMClientMachine(
    Display* ,
    Window ,
    XTextProperty*
);
extern XWMHints *XGetWMHints(
    Display* ,
    Window
);
extern int XGetWMIconName(
    Display* ,
    Window ,
    XTextProperty*
);
extern int XGetWMName(
    Display* ,
    Window ,
    XTextProperty*
);
extern int XGetWMNormalHints(
    Display* ,
    Window ,
    XSizeHints* ,
    long*
);
extern int XGetWMSizeHints(
    Display* ,
    Window ,
    XSizeHints* ,
    long* ,
    Atom
);
extern int XGetZoomHints(
    Display* ,
    Window ,
    XSizeHints*
);
extern void XIntersectRegion(
    XRegion ,
    XRegion ,
    XRegion
);
extern int XLookupString(
    XKeyEvent* ,
    char* ,
    int ,
    KeySym* ,
    XComposeStatus*
);
extern int XMatchVisualInfo(
    Display* ,
    int ,
    int ,
    int ,
    XVisualInfo*
);
extern void XOffsetRegion(
    XRegion ,
    int ,
    int
);
extern int XPointInRegion(
    XRegion ,
    int ,
    int
);
extern XRegion XPolygonRegion(
    XPoint* ,
    int ,
    int
);
extern int XRectInRegion(
    XRegion ,
    int ,
    int ,
    unsigned int ,
    unsigned int
);
extern int XSaveContext(
    Display* ,
    XID ,
    XContext ,
    const char*
);
extern void XSetClassHint(
    Display* ,
    Window ,
    XClassHint*
);
extern void XSetIconSizes(
    Display* ,
    Window ,
    XIconSize* ,
    int
);
extern void XSetNormalHints(
    Display* ,
    Window ,
    XSizeHints*
);
extern void XSetRGBColormaps(
    Display* ,
    Window ,
    XStandardColormap* ,
    int ,
    Atom
);
extern void XSetSizeHints(
    Display* ,
    Window ,
    XSizeHints* ,
    Atom
);
extern void XSetStandardProperties(
    Display* ,
    Window ,
    const char* ,
    const char* ,
    Pixmap ,
    char** ,
    int ,
    XSizeHints*
);
extern void XSetTextProperty(
    Display* ,
    Window ,
    XTextProperty* ,
    Atom
);
extern void XSetWMHints(
    Display* ,
    Window ,
    XWMHints*
);
extern void XSetWMIconName(
    Display* ,
    Window ,
    XTextProperty*
);
extern void XSetWMName(
    Display* ,
    Window ,
    XTextProperty*
);
extern void XSetWMNormalHints(
    Display* ,
    Window ,
    XSizeHints*
);
extern void XSetWMProperties(
    Display* ,
    Window ,
    XTextProperty* ,
    XTextProperty* ,
    char** ,
    int ,
    XSizeHints* ,
    XWMHints* ,
    XClassHint*
);
extern void XmbSetWMProperties(
    Display* ,
    Window ,
    const char* ,
    const char* ,
    char** ,
    int ,
    XSizeHints* ,
    XWMHints* ,
    XClassHint*
);
extern void XSetWMSizeHints(
    Display* ,
    Window ,
    XSizeHints* ,
    Atom
);
extern void XSetRegion(
    Display* ,
    GC ,
    XRegion
);
extern void XSetStandardColormap(
    Display* ,
    Window ,
    XStandardColormap* ,
    Atom
);
extern void XSetZoomHints(
    Display* ,
    Window ,
    XSizeHints*
);
extern void XShrinkRegion(
    XRegion ,
    int ,
    int
);
extern void XSubtractRegion(
    XRegion ,
    XRegion ,
    XRegion
);
extern int XmbTextListToTextProperty(
    Display* ,
    char** ,
    int ,
    XICCEncodingStyle ,
    XTextProperty*
);
extern int XwcTextListToTextProperty(
    Display* ,
    wchar_t** ,
    int ,
    XICCEncodingStyle ,
    XTextProperty*
);
extern void XwcFreeStringList(
    wchar_t**
);
extern int XTextPropertyToStringList(
    XTextProperty* ,
    char*** ,
    int*
);
extern int XmbTextPropertyToTextList(
    Display* ,
    XTextProperty* ,
    char*** ,
    int*
);
extern int XwcTextPropertyToTextList(
    Display* ,
    XTextProperty* ,
    wchar_t*** ,
    int*
);
extern void XUnionRectWithRegion(
    XRectangle* ,
    XRegion ,
    XRegion
);
extern void XUnionRegion(
    XRegion ,
    XRegion ,
    XRegion
);
extern int XWMGeometry(
    Display* ,
    int ,
    const char* ,
    const char* ,
    unsigned int ,
    XSizeHints* ,
    int* ,
    int* ,
    int* ,
    int* ,
    int*
);
extern void XXorRegion(
    XRegion ,
    XRegion ,
    XRegion
);
#undef Region
extern void XSetDashes(Display *display, GC gc, int dash_offset,
    const char *dash_list, int n);
extern XModifierKeymap * XGetModifierMapping(Display *d);
extern XImage * XCreateImage(Display *d, Visual *v, unsigned int ui1,
    int i1, int i2, char *cp, unsigned int ui2,
    unsigned int ui3, int i3, int i4);
extern XImage * XGetImage(Display *d, Drawable dr, int i1, int i2,
    unsigned int ui1, unsigned int ui2,
    unsigned long ul, int i3);
extern char * XGetAtomName(Display *d, Atom a);
extern char * XKeysymToString(KeySym k);
extern Colormap XCreateColormap(Display *d, Window w, Visual *v,
    int i);
extern GContext XGContextFromGC(GC g);
extern KeySym XKeycodeToKeysym(Display *d, KeyCode k, int i);
extern KeySym XStringToKeysym(const char *c);
extern Window XRootWindow(Display *d, int i);
extern XErrorHandler XSetErrorHandler(XErrorHandler x);
extern int XAllocColor(Display *d, Colormap c, XColor *xp);
extern void XBell(Display *d, int i);
extern void XChangeProperty(Display *d, Window w, Atom a1,
    Atom a2, int i1, int i2,
    const unsigned char *c, int i3);
extern void XChangeWindowAttributes(Display *d, Window w,
    unsigned long ul, XSetWindowAttributes *x);
extern void XConfigureWindow(Display *d, Window w,
    unsigned int i, XWindowChanges *x);
extern void XCopyArea(Display *d, Drawable dr1, Drawable dr2,
    GC g, int i1, int i2, unsigned int ui1,
    unsigned int ui2, int i3, int i4);
extern void XCopyPlane(Display *d, Drawable dr1, Drawable dr2,
    GC g, int i1, int i2, unsigned int ui1,
    unsigned int ui2, int i3, int i4,
    unsigned long ul);
extern Pixmap XCreateBitmapFromData(Display *display, Drawable d,
    const char *data, unsigned int width,
    unsigned int height);
extern void XDefineCursor(Display *d, Window w, XCursor c);
extern void XDestroyWindow(Display *d, Window w);
extern void XDrawArc(Display *d, Drawable dr, GC g, int i1,
    int i2, unsigned int ui1, unsigned int ui2,
    int i3, int i4);
extern void XDrawLines(Display *d, Drawable dr, GC g, XPoint *x,
    int i1, int i2);
extern void XDrawRectangle(Display *d, Drawable dr, GC g, int i1,
    int i2, unsigned int ui1, unsigned int ui2);
extern void XFillArc(Display *d, Drawable dr, GC g, int i1,
    int i2, unsigned int ui1, unsigned int ui2,
    int i3, int i4);
extern void XFillPolygon(Display *d, Drawable dr, GC g,
    XPoint *x, int i1, int i2, int i3);
extern void XFillRectangles(Display *d, Drawable dr, GC g,
    XRectangle *x, int i);
extern void XFreeColormap(Display *d, Colormap c);
extern void XFreeColors(Display *d, Colormap c,
    unsigned long *ulp, int i, unsigned long ul);
extern void XFreeModifiermap(XModifierKeymap *x);
extern int XGetGeometry(Display *d, Drawable dr, Window *w,
    int *i1, int *i2, unsigned int *ui1,
    unsigned int *ui2, unsigned int *ui3,
    unsigned int *ui4);
extern int XGetWindowProperty(Display *d, Window w, Atom a1,
    long l1, long l2, int b, Atom a2, Atom *ap,
    int *ip, unsigned long *ulp1,
    unsigned long *ulp2, unsigned char **cpp);
extern int XGrabKeyboard(Display *d, Window w, int b, int i1,
    int i2, Time t);
extern int XGrabPointer(Display *d, Window w1, int b,
    unsigned int ui, int i1, int i2, Window w2,
    XCursor c, Time t);
extern KeyCode XKeysymToKeycode(Display *d, KeySym k);
extern void XMapWindow(Display *d, Window w);
extern void XMoveResizeWindow(Display *d, Window w, int i1,
    int i2, unsigned int ui1, unsigned int ui2);
extern void XMoveWindow(Display *d, Window w, int i1, int i2);
extern int XQueryPointer(Display *d, Window w1, Window *w2,
    Window *w3, int *i1, int *i2, int *i3,
    int *i4, unsigned int *ui);
extern void XRaiseWindow(Display *d, Window w);
extern void XRefreshKeyboardMapping(XMappingEvent *x);
extern void XResizeWindow(Display *d, Window w, unsigned int ui1,
    unsigned int ui2);
extern void XSelectInput(Display *d, Window w, long l);
extern int XSendEvent(Display *d, Window w, int b, long l,
    XEvent *x);
extern void XSetIconName(Display *d, Window w, const char *c);
extern void XSetInputFocus(Display *d, Window w, int i, Time t);
extern void XSetSelectionOwner(Display *d, Atom a, Window w,
    Time t);
extern void XSetWindowBackground(Display *d, Window w,
    unsigned long ul);
extern void XSetWindowBackgroundPixmap(Display *d, Window w,
    Pixmap p);
extern void XSetWindowBorder(Display *d, Window w,
    unsigned long ul);
extern void XSetWindowBorderPixmap(Display *d, Window w,
    Pixmap p);
extern void XSetWindowBorderWidth(Display *d, Window w,
    unsigned int ui);
extern void XSetWindowColormap(Display *d, Window w, Colormap c);
extern void XUngrabKeyboard(Display *d, Time t);
extern void XUngrabPointer(Display *d, Time t);
extern void XUnmapWindow(Display *d, Window w);
extern void TkPutImage(unsigned long *colors, int ncolors,
    Display *display, Drawable d, GC gc,
    XImage *image, int src_x, int src_y,
    int dest_x, int dest_y, unsigned int width,
    unsigned int height);
extern int XParseColor(Display *display, Colormap map,
    const char *spec, XColor *colorPtr);
extern GC XCreateGC(Display *display, Drawable d,
    unsigned long valuemask, XGCValues *values);
extern void XFreeGC(Display *display, GC gc);
extern Atom XInternAtom(Display *display,
    const char *atom_name, int only_if_exists);
extern void XSetBackground(Display *display, GC gc,
    unsigned long foreground);
extern void XSetForeground(Display *display, GC gc,
    unsigned long foreground);
extern void XSetClipMask(Display *display, GC gc, Pixmap pixmap);
extern void XSetClipOrigin(Display *display, GC gc,
    int clip_x_origin, int clip_y_origin);
extern void XSetTSOrigin(Display *display, GC gc,
    int ts_x_origin, int ts_y_origin);
extern void XChangeGC(Display *d, GC gc, unsigned long mask,
    XGCValues *values);
extern void XSetFont(Display *display, GC gc, Font font);
extern void XSetArcMode(Display *display, GC gc, int arc_mode);
extern void XSetStipple(Display *display, GC gc, Pixmap stipple);
extern void XSetFillRule(Display *display, GC gc, int fill_rule);
extern void XSetFillStyle(Display *display, GC gc,
    int fill_style);
extern void XSetFunction(Display *display, GC gc, int function);
extern void XSetLineAttributes(Display *display, GC gc,
    unsigned int line_width, int line_style,
    int cap_style, int join_style);
extern int _XInitImageFuncPtrs(XImage *image);
extern XIC XCreateIC(void);
extern XVisualInfo * XGetVisualInfo(Display *display, long vinfo_mask,
    XVisualInfo *vinfo_template,
    int *nitems_return);
extern void XSetWMClientMachine(Display *display, Window w,
    XTextProperty *text_prop);
extern int XStringListToTextProperty(char **list, int count,
    XTextProperty *text_prop_return);
extern void XDrawSegments(Display *display, Drawable d, GC gc,
    XSegment *segments, int nsegments);
extern void XForceScreenSaver(Display *display, int mode);
extern void XDrawLine(Display *d, Drawable dr, GC g, int x1,
    int y1, int x2, int y2);
extern void XFillRectangle(Display *display, Drawable d, GC gc,
    int x, int y, unsigned int width,
    unsigned int height);
extern void XClearWindow(Display *d, Window w);
extern void XDrawPoint(Display *display, Drawable d, GC gc,
    int x, int y);
extern void XDrawPoints(Display *display, Drawable d, GC gc,
    XPoint *points, int npoints, int mode);
extern void XWarpPointer(Display *display, Window src_w,
    Window dest_w, int src_x, int src_y,
    unsigned int src_width,
    unsigned int src_height, int dest_x,
    int dest_y);
extern void XQueryColor(Display *display, Colormap colormap,
    XColor *def_in_out);
extern void XQueryColors(Display *display, Colormap colormap,
    XColor *defs_in_out, int ncolors);
extern int XQueryTree(Display *d, Window w1, Window *w2,
    Window *w3, Window **w4, unsigned int *ui);
extern int XSync(Display *display, int flag);
typedef struct TkIntXlibStubs {
    int magic;
    struct TkIntXlibStubHooks *hooks;
    void (*xSetDashes) (Display *display, GC gc, int dash_offset, const char *dash_list, int n);
    XModifierKeymap * (*xGetModifierMapping) (Display *d);
    XImage * (*xCreateImage) (Display *d, Visual *v, unsigned int ui1, int i1, int i2, char *cp, unsigned int ui2, unsigned int ui3, int i3, int i4);
    XImage * (*xGetImage) (Display *d, Drawable dr, int i1, int i2, unsigned int ui1, unsigned int ui2, unsigned long ul, int i3);
    char * (*xGetAtomName) (Display *d, Atom a);
    char * (*xKeysymToString) (KeySym k);
    Colormap (*xCreateColormap) (Display *d, Window w, Visual *v, int i);
    GContext (*xGContextFromGC) (GC g);
    KeySym (*xKeycodeToKeysym) (Display *d, KeyCode k, int i);
    KeySym (*xStringToKeysym) (const char *c);
    Window (*xRootWindow) (Display *d, int i);
    XErrorHandler (*xSetErrorHandler) (XErrorHandler x);
    int (*xAllocColor) (Display *d, Colormap c, XColor *xp);
    void (*xBell) (Display *d, int i);
    void (*xChangeProperty) (Display *d, Window w, Atom a1, Atom a2, int i1, int i2, const unsigned char *c, int i3);
    void (*xChangeWindowAttributes) (Display *d, Window w, unsigned long ul, XSetWindowAttributes *x);
    void (*xConfigureWindow) (Display *d, Window w, unsigned int i, XWindowChanges *x);
    void (*xCopyArea) (Display *d, Drawable dr1, Drawable dr2, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2, int i3, int i4);
    void (*xCopyPlane) (Display *d, Drawable dr1, Drawable dr2, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2, int i3, int i4, unsigned long ul);
    Pixmap (*xCreateBitmapFromData) (Display *display, Drawable d, const char *data, unsigned int width, unsigned int height);
    void (*xDefineCursor) (Display *d, Window w, XCursor c);
    void (*xDestroyWindow) (Display *d, Window w);
    void (*xDrawArc) (Display *d, Drawable dr, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2, int i3, int i4);
    void (*xDrawLines) (Display *d, Drawable dr, GC g, XPoint *x, int i1, int i2);
    void (*xDrawRectangle) (Display *d, Drawable dr, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2);
    void (*xFillArc) (Display *d, Drawable dr, GC g, int i1, int i2, unsigned int ui1, unsigned int ui2, int i3, int i4);
    void (*xFillPolygon) (Display *d, Drawable dr, GC g, XPoint *x, int i1, int i2, int i3);
    void (*xFillRectangles) (Display *d, Drawable dr, GC g, XRectangle *x, int i);
    void (*xFreeColormap) (Display *d, Colormap c);
    void (*xFreeColors) (Display *d, Colormap c, unsigned long *ulp, int i, unsigned long ul);
    void (*xFreeModifiermap) (XModifierKeymap *x);
    int (*xGetGeometry) (Display *d, Drawable dr, Window *w, int *i1, int *i2, unsigned int *ui1, unsigned int *ui2, unsigned int *ui3, unsigned int *ui4);
    int (*xGetWindowProperty) (Display *d, Window w, Atom a1, long l1, long l2, int b, Atom a2, Atom *ap, int *ip, unsigned long *ulp1, unsigned long *ulp2, unsigned char **cpp);
    int (*xGrabKeyboard) (Display *d, Window w, int b, int i1, int i2, Time t);
    int (*xGrabPointer) (Display *d, Window w1, int b, unsigned int ui, int i1, int i2, Window w2, XCursor c, Time t);
    KeyCode (*xKeysymToKeycode) (Display *d, KeySym k);
    void (*xMapWindow) (Display *d, Window w);
    void (*xMoveResizeWindow) (Display *d, Window w, int i1, int i2, unsigned int ui1, unsigned int ui2);
    void (*xMoveWindow) (Display *d, Window w, int i1, int i2);
    int (*xQueryPointer) (Display *d, Window w1, Window *w2, Window *w3, int *i1, int *i2, int *i3, int *i4, unsigned int *ui);
    void (*xRaiseWindow) (Display *d, Window w);
    void (*xRefreshKeyboardMapping) (XMappingEvent *x);
    void (*xResizeWindow) (Display *d, Window w, unsigned int ui1, unsigned int ui2);
    void (*xSelectInput) (Display *d, Window w, long l);
    int (*xSendEvent) (Display *d, Window w, int b, long l, XEvent *x);
    void (*xSetIconName) (Display *d, Window w, const char *c);
    void (*xSetInputFocus) (Display *d, Window w, int i, Time t);
    void (*xSetSelectionOwner) (Display *d, Atom a, Window w, Time t);
    void (*xSetWindowBackground) (Display *d, Window w, unsigned long ul);
    void (*xSetWindowBackgroundPixmap) (Display *d, Window w, Pixmap p);
    void (*xSetWindowBorder) (Display *d, Window w, unsigned long ul);
    void (*xSetWindowBorderPixmap) (Display *d, Window w, Pixmap p);
    void (*xSetWindowBorderWidth) (Display *d, Window w, unsigned int ui);
    void (*xSetWindowColormap) (Display *d, Window w, Colormap c);
    void (*xUngrabKeyboard) (Display *d, Time t);
    void (*xUngrabPointer) (Display *d, Time t);
    void (*xUnmapWindow) (Display *d, Window w);
    void (*tkPutImage) (unsigned long *colors, int ncolors, Display *display, Drawable d, GC gc, XImage *image, int src_x, int src_y, int dest_x, int dest_y, unsigned int width, unsigned int height);
    int (*xParseColor) (Display *display, Colormap map, const char *spec, XColor *colorPtr);
    GC (*xCreateGC) (Display *display, Drawable d, unsigned long valuemask, XGCValues *values);
    void (*xFreeGC) (Display *display, GC gc);
    Atom (*xInternAtom) (Display *display, const char *atom_name, int only_if_exists);
    void (*xSetBackground) (Display *display, GC gc, unsigned long foreground);
    void (*xSetForeground) (Display *display, GC gc, unsigned long foreground);
    void (*xSetClipMask) (Display *display, GC gc, Pixmap pixmap);
    void (*xSetClipOrigin) (Display *display, GC gc, int clip_x_origin, int clip_y_origin);
    void (*xSetTSOrigin) (Display *display, GC gc, int ts_x_origin, int ts_y_origin);
    void (*xChangeGC) (Display *d, GC gc, unsigned long mask, XGCValues *values);
    void (*xSetFont) (Display *display, GC gc, Font font);
    void (*xSetArcMode) (Display *display, GC gc, int arc_mode);
    void (*xSetStipple) (Display *display, GC gc, Pixmap stipple);
    void (*xSetFillRule) (Display *display, GC gc, int fill_rule);
    void (*xSetFillStyle) (Display *display, GC gc, int fill_style);
    void (*xSetFunction) (Display *display, GC gc, int function);
    void (*xSetLineAttributes) (Display *display, GC gc, unsigned int line_width, int line_style, int cap_style, int join_style);
    int (*_XInitImageFuncPtrs) (XImage *image);
    XIC (*xCreateIC) (void);
    XVisualInfo * (*xGetVisualInfo) (Display *display, long vinfo_mask, XVisualInfo *vinfo_template, int *nitems_return);
    void (*xSetWMClientMachine) (Display *display, Window w, XTextProperty *text_prop);
    int (*xStringListToTextProperty) (char **list, int count, XTextProperty *text_prop_return);
    void (*xDrawSegments) (Display *display, Drawable d, GC gc, XSegment *segments, int nsegments);
    void (*xForceScreenSaver) (Display *display, int mode);
    void (*xDrawLine) (Display *d, Drawable dr, GC g, int x1, int y1, int x2, int y2);
    void (*xFillRectangle) (Display *display, Drawable d, GC gc, int x, int y, unsigned int width, unsigned int height);
    void (*xClearWindow) (Display *d, Window w);
    void (*xDrawPoint) (Display *display, Drawable d, GC gc, int x, int y);
    void (*xDrawPoints) (Display *display, Drawable d, GC gc, XPoint *points, int npoints, int mode);
    void (*xWarpPointer) (Display *display, Window src_w, Window dest_w, int src_x, int src_y, unsigned int src_width, unsigned int src_height, int dest_x, int dest_y);
    void (*xQueryColor) (Display *display, Colormap colormap, XColor *def_in_out);
    void (*xQueryColors) (Display *display, Colormap colormap, XColor *defs_in_out, int ncolors);
    int (*xQueryTree) (Display *d, Window w1, Window *w2, Window *w3, Window **w4, unsigned int *ui);
    int (*xSync) (Display *display, int flag);
} TkIntXlibStubs;
extern TkIntXlibStubs *tkIntXlibStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#undef Cursor
#undef Region
typedef struct Tk_BindingTable_ *Tk_BindingTable;
typedef struct Tk_Canvas_ *Tk_Canvas;
typedef struct Tk_Cursor_ *Tk_Cursor;
typedef struct Tk_ErrorHandler_ *Tk_ErrorHandler;
typedef struct Tk_Font_ *Tk_Font;
typedef struct Tk_Image__ *Tk_Image;
typedef struct Tk_ImageMaster_ *Tk_ImageMaster;
typedef struct Tk_OptionTable_ *Tk_OptionTable;
typedef struct Tk_PostscriptInfo_ *Tk_PostscriptInfo;
typedef struct Tk_TextLayout_ *Tk_TextLayout;
typedef struct Tk_Window_ *Tk_Window;
typedef struct Tk_3DBorder_ *Tk_3DBorder;
typedef struct Tk_Style_ *Tk_Style;
typedef struct Tk_StyleEngine_ *Tk_StyleEngine;
typedef struct Tk_StyledElement_ *Tk_StyledElement;
typedef const char *Tk_Uid;
typedef enum {
    TK_OPTION_BOOLEAN,
    TK_OPTION_INT,
    TK_OPTION_DOUBLE,
    TK_OPTION_STRING,
    TK_OPTION_STRING_TABLE,
    TK_OPTION_COLOR,
    TK_OPTION_FONT,
    TK_OPTION_BITMAP,
    TK_OPTION_BORDER,
    TK_OPTION_RELIEF,
    TK_OPTION_CURSOR,
    TK_OPTION_JUSTIFY,
    TK_OPTION_ANCHOR,
    TK_OPTION_SYNONYM,
    TK_OPTION_PIXELS,
    TK_OPTION_WINDOW,
    TK_OPTION_END,
    TK_OPTION_CUSTOM,
    TK_OPTION_STYLE
} Tk_OptionType;
typedef struct Tk_OptionSpec {
    Tk_OptionType type;
    const char *optionName;
    const char *dbName;
    const char *dbClass;
    const char *defValue;
    int objOffset;
    int internalOffset;
    int flags;
    ClientData clientData;
    int typeMask;
} Tk_OptionSpec;
#define TK_OPTION_NULL_OK (1 << 0)
#define TK_OPTION_DONT_SET_DEFAULT (1 << 3)
typedef int (Tk_CustomOptionSetProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj **value, char *widgRec, int offset, char *saveInternalPtr, int flags);
typedef Tcl_Obj *(Tk_CustomOptionGetProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset);
typedef void (Tk_CustomOptionRestoreProc) (ClientData clientData, Tk_Window tkwin, char *internalPtr, char *saveInternalPtr);
typedef void (Tk_CustomOptionFreeProc) (ClientData clientData, Tk_Window tkwin, char *internalPtr);
typedef struct Tk_ObjCustomOption {
    const char *name;
    Tk_CustomOptionSetProc *setProc;
    Tk_CustomOptionGetProc *getProc;
    Tk_CustomOptionRestoreProc *restoreProc;
    Tk_CustomOptionFreeProc *freeProc;
    ClientData clientData;
} Tk_ObjCustomOption;
#define Tk_Offset(type,field) ((int) offsetof(type, field))
typedef struct Tk_SavedOption {
    struct TkOption *optionPtr;
    Tcl_Obj *valuePtr;
    double internalForm;
} Tk_SavedOption;
#define TK_NUM_SAVED_OPTIONS 20
typedef struct Tk_SavedOptions {
    char *recordPtr;
    Tk_Window tkwin;
    int numItems;
    Tk_SavedOption items[20];
    struct Tk_SavedOptions *nextPtr;
} Tk_SavedOptions;
typedef int (Tk_OptionParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
typedef char *(Tk_OptionPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
typedef struct Tk_CustomOption {
    Tk_OptionParseProc *parseProc;
    Tk_OptionPrintProc *printProc;
    ClientData clientData;
} Tk_CustomOption;
typedef struct Tk_ConfigSpec {
    int type;
    char *argvName;
    Tk_Uid dbName;
    Tk_Uid dbClass;
    Tk_Uid defValue;
    int offset;
    int specFlags;
    Tk_CustomOption *customPtr;
} Tk_ConfigSpec;
typedef enum {
    TK_CONFIG_BOOLEAN, TK_CONFIG_INT, TK_CONFIG_DOUBLE, TK_CONFIG_STRING,
    TK_CONFIG_UID, TK_CONFIG_COLOR, TK_CONFIG_FONT, TK_CONFIG_BITMAP,
    TK_CONFIG_BORDER, TK_CONFIG_RELIEF, TK_CONFIG_CURSOR,
    TK_CONFIG_ACTIVE_CURSOR, TK_CONFIG_JUSTIFY, TK_CONFIG_ANCHOR,
    TK_CONFIG_SYNONYM, TK_CONFIG_CAP_STYLE, TK_CONFIG_JOIN_STYLE,
    TK_CONFIG_PIXELS, TK_CONFIG_MM, TK_CONFIG_WINDOW, TK_CONFIG_CUSTOM,
    TK_CONFIG_END
} Tk_ConfigTypes;
#define TK_CONFIG_ARGV_ONLY 1
#define TK_CONFIG_OBJS 0x80
#define TK_CONFIG_NULL_OK (1 << 0)
#define TK_CONFIG_COLOR_ONLY (1 << 1)
#define TK_CONFIG_MONO_ONLY (1 << 2)
#define TK_CONFIG_DONT_SET_DEFAULT (1 << 3)
#define TK_CONFIG_OPTION_SPECIFIED (1 << 4)
#define TK_CONFIG_USER_BIT 0x100
typedef struct {
    char *key;
    int type;
    char *src;
    char *dst;
    char *help;
} Tk_ArgvInfo;
#define TK_ARGV_CONSTANT 15
#define TK_ARGV_INT 16
#define TK_ARGV_STRING 17
#define TK_ARGV_UID 18
#define TK_ARGV_REST 19
#define TK_ARGV_FLOAT 20
#define TK_ARGV_FUNC 21
#define TK_ARGV_GENFUNC 22
#define TK_ARGV_HELP 23
#define TK_ARGV_CONST_OPTION 24
#define TK_ARGV_OPTION_VALUE 25
#define TK_ARGV_OPTION_NAME_VALUE 26
#define TK_ARGV_END 27
#define TK_ARGV_NO_DEFAULTS 0x1
#define TK_ARGV_NO_LEFTOVERS 0x2
#define TK_ARGV_NO_ABBREV 0x4
#define TK_ARGV_DONT_SKIP_FIRST_ARG 0x8
typedef enum {
    TK_DEFER_EVENT, TK_PROCESS_EVENT, TK_DISCARD_EVENT
} Tk_RestrictAction;
#define TK_WIDGET_DEFAULT_PRIO 20
#define TK_STARTUP_FILE_PRIO 40
#define TK_USER_DEFAULT_PRIO 60
#define TK_INTERACTIVE_PRIO 80
#define TK_MAX_PRIO 100
#define TK_RELIEF_NULL -1
#define TK_RELIEF_FLAT 0
#define TK_RELIEF_GROOVE 1
#define TK_RELIEF_RAISED 2
#define TK_RELIEF_RIDGE 3
#define TK_RELIEF_SOLID 4
#define TK_RELIEF_SUNKEN 5
#define TK_3D_FLAT_GC 1
#define TK_3D_LIGHT_GC 2
#define TK_3D_DARK_GC 3
#define TK_NOTIFY_SHARE 20
typedef enum {
    TK_ANCHOR_N, TK_ANCHOR_NE, TK_ANCHOR_E, TK_ANCHOR_SE,
    TK_ANCHOR_S, TK_ANCHOR_SW, TK_ANCHOR_W, TK_ANCHOR_NW,
    TK_ANCHOR_CENTER
} Tk_Anchor;
typedef enum {
    TK_JUSTIFY_LEFT, TK_JUSTIFY_RIGHT, TK_JUSTIFY_CENTER
} Tk_Justify;
typedef struct Tk_FontMetrics {
    int ascent;
    int descent;
    int linespace;
} Tk_FontMetrics;
#define TK_WHOLE_WORDS 1
#define TK_AT_LEAST_ONE 2
#define TK_PARTIAL_OK 4
#define TK_IGNORE_TABS 8
#define TK_IGNORE_NEWLINES 16
typedef Window (Tk_ClassCreateProc) (Tk_Window tkwin, Window parent, ClientData instanceData);
typedef void (Tk_ClassWorldChangedProc) (ClientData instanceData);
typedef void (Tk_ClassModalProc) (Tk_Window tkwin, XEvent *eventPtr);
typedef struct Tk_ClassProcs {
    unsigned int size;
    Tk_ClassWorldChangedProc *worldChangedProc;
    Tk_ClassCreateProc *createProc;
    Tk_ClassModalProc *modalProc;
} Tk_ClassProcs;
#define Tk_GetClassProc(procs,which) (((procs) == NULL) ? NULL : (((procs)->size <= Tk_Offset(Tk_ClassProcs, which)) ? NULL:(procs)->which))
typedef void (Tk_GeomRequestProc) (ClientData clientData, Tk_Window tkwin);
typedef void (Tk_GeomLostSlaveProc) (ClientData clientData, Tk_Window tkwin);
typedef struct Tk_GeomMgr {
    const char *name;
    Tk_GeomRequestProc *requestProc;
    Tk_GeomLostSlaveProc *lostSlaveProc;
} Tk_GeomMgr;
#define TK_SCROLL_MOVETO 1
#define TK_SCROLL_PAGES 2
#define TK_SCROLL_UNITS 3
#define TK_SCROLL_ERROR 4
#define VirtualEvent (MappingNotify + 1)
#define ActivateNotify (MappingNotify + 2)
#define DeactivateNotify (MappingNotify + 3)
#define MouseWheelEvent (MappingNotify + 4)
#define TK_LASTEVENT (MappingNotify + 5)
#define MouseWheelMask (1L << 28)
#define ActivateMask (1L << 29)
#define VirtualEventMask (1L << 30)
typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    Display *display;
    Window event;
    Window root;
    Window subwindow;
    Time time;
    int x, y;
    int x_root, y_root;
    unsigned int state;
    Tk_Uid name;
    int same_screen;
    Tcl_Obj *user_data;
} XVirtualEvent;
typedef struct {
    int type;
    unsigned long serial;
    int send_event;
    Display *display;
    Window window;
} XActivateDeactivateEvent;
typedef XActivateDeactivateEvent XActivateEvent;
typedef XActivateDeactivateEvent XDeactivateEvent;
#define Tk_Display(tkwin) (((Tk_FakeWin *) (tkwin))->display)
#define Tk_ScreenNumber(tkwin) (((Tk_FakeWin *) (tkwin))->screenNum)
#define Tk_Screen(tkwin) (ScreenOfDisplay(Tk_Display(tkwin), Tk_ScreenNumber(tkwin)))
#define Tk_Depth(tkwin) (((Tk_FakeWin *) (tkwin))->depth)
#define Tk_Visual(tkwin) (((Tk_FakeWin *) (tkwin))->visual)
#define Tk_WindowId(tkwin) (((Tk_FakeWin *) (tkwin))->window)
#define Tk_PathName(tkwin) (((Tk_FakeWin *) (tkwin))->pathName)
#define Tk_Name(tkwin) (((Tk_FakeWin *) (tkwin))->nameUid)
#define Tk_Class(tkwin) (((Tk_FakeWin *) (tkwin))->classUid)
#define Tk_X(tkwin) (((Tk_FakeWin *) (tkwin))->changes.x)
#define Tk_Y(tkwin) (((Tk_FakeWin *) (tkwin))->changes.y)
#define Tk_Width(tkwin) (((Tk_FakeWin *) (tkwin))->changes.width)
#define Tk_Height(tkwin) (((Tk_FakeWin *) (tkwin))->changes.height)
#define Tk_Changes(tkwin) (&((Tk_FakeWin *) (tkwin))->changes)
#define Tk_Attributes(tkwin) (&((Tk_FakeWin *) (tkwin))->atts)
#define Tk_IsEmbedded(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_EMBEDDED)
#define Tk_IsContainer(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_CONTAINER)
#define Tk_IsMapped(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_MAPPED)
#define Tk_IsTopLevel(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_TOP_LEVEL)
#define Tk_HasWrapper(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_HAS_WRAPPER)
#define Tk_WinManaged(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_WIN_MANAGED)
#define Tk_TopWinHierarchy(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_TOP_HIERARCHY)
#define Tk_IsManageable(tkwin) (((Tk_FakeWin *) (tkwin))->flags & TK_WM_MANAGEABLE)
#define Tk_ReqWidth(tkwin) (((Tk_FakeWin *) (tkwin))->reqWidth)
#define Tk_ReqHeight(tkwin) (((Tk_FakeWin *) (tkwin))->reqHeight)
#define Tk_InternalBorderWidth(tkwin) (((Tk_FakeWin *) (tkwin))->internalBorderLeft)
#define Tk_InternalBorderLeft(tkwin) (((Tk_FakeWin *) (tkwin))->internalBorderLeft)
#define Tk_InternalBorderRight(tkwin) (((Tk_FakeWin *) (tkwin))->internalBorderRight)
#define Tk_InternalBorderTop(tkwin) (((Tk_FakeWin *) (tkwin))->internalBorderTop)
#define Tk_InternalBorderBottom(tkwin) (((Tk_FakeWin *) (tkwin))->internalBorderBottom)
#define Tk_MinReqWidth(tkwin) (((Tk_FakeWin *) (tkwin))->minReqWidth)
#define Tk_MinReqHeight(tkwin) (((Tk_FakeWin *) (tkwin))->minReqHeight)
#define Tk_Parent(tkwin) (((Tk_FakeWin *) (tkwin))->parentPtr)
#define Tk_Colormap(tkwin) (((Tk_FakeWin *) (tkwin))->atts.colormap)
typedef struct Tk_FakeWin {
    Display *display;
    char *dummy1;
    int screenNum;
    Visual *visual;
    int depth;
    Window window;
    char *dummy2;
    char *dummy3;
    Tk_Window parentPtr;
    char *dummy4;
    char *dummy5;
    char *pathName;
    Tk_Uid nameUid;
    Tk_Uid classUid;
    XWindowChanges changes;
    unsigned int dummy6;
    XSetWindowAttributes atts;
    unsigned long dummy7;
    unsigned int flags;
    char *dummy8;
    ClientData *dummy10;
    int dummy11;
    int dummy12;
    char *dummy13;
    char *dummy14;
    ClientData dummy15;
    int reqWidth, reqHeight;
    int internalBorderLeft;
    char *dummy16;
    char *dummy17;
    ClientData dummy18;
    char *dummy19;
    int internalBorderRight;
    int internalBorderTop;
    int internalBorderBottom;
    int minReqWidth;
    int minReqHeight;
} Tk_FakeWin;
#define TK_MAPPED 1
#define TK_TOP_LEVEL 2
#define TK_ALREADY_DEAD 4
#define TK_NEED_CONFIG_NOTIFY 8
#define TK_GRAB_FLAG 0x10
#define TK_CHECKED_IC 0x20
#define TK_DONT_DESTROY_WINDOW 0x40
#define TK_WM_COLORMAP_WINDOW 0x80
#define TK_EMBEDDED 0x100
#define TK_CONTAINER 0x200
#define TK_BOTH_HALVES 0x400
#define TK_DEFER_MODAL 0x800
#define TK_WRAPPER 0x1000
#define TK_REPARENTED 0x2000
#define TK_ANONYMOUS_WINDOW 0x4000
#define TK_HAS_WRAPPER 0x8000
#define TK_WIN_MANAGED 0x10000
#define TK_TOP_HIERARCHY 0x20000
#define TK_PROP_PROPCHANGE 0x40000
#define TK_WM_MANAGEABLE 0x80000
typedef enum {
    TK_STATE_NULL = -1, TK_STATE_ACTIVE, TK_STATE_DISABLED,
    TK_STATE_NORMAL, TK_STATE_HIDDEN
} Tk_State;
typedef struct Tk_SmoothMethod {
    char *name;
    int (*coordProc) (Tk_Canvas canvas, double *pointPtr, int numPoints, int numSteps, XPoint xPoints[], double dblPoints[]);
    void (*postscriptProc) (Tcl_Interp *interp, Tk_Canvas canvas, double *coordPtr, int numPoints, int numSteps);
} Tk_SmoothMethod;
#define TK_TAG_SPACE 3
typedef struct Tk_Item {
    int id;
    struct Tk_Item *nextPtr;
    Tk_Uid staticTagSpace[3];
    Tk_Uid *tagPtr;
    int tagSpace;
    int numTags;
    struct Tk_ItemType *typePtr;
    int x1, y1, x2, y2;
    struct Tk_Item *prevPtr;
    Tk_State state;
    char *reserved1;
    int redraw_flags;
} Tk_Item;
#define TK_ITEM_STATE_DEPENDANT 1
#define TK_ITEM_DONT_REDRAW 2
typedef int Tk_ItemCreateProc (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Item *itemPtr, int argc, Tcl_Obj *const objv[]);
typedef int Tk_ItemConfigureProc (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Item *itemPtr, int argc, Tcl_Obj *const objv[], int flags);
typedef int Tk_ItemCoordProc (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Item *itemPtr, int argc, Tcl_Obj *const argv[]);
typedef void Tk_ItemDeleteProc (Tk_Canvas canvas, Tk_Item *itemPtr, Display *display);
typedef void Tk_ItemDisplayProc (Tk_Canvas canvas, Tk_Item *itemPtr, Display *display, Drawable dst, int x, int y, int width, int height);
typedef double Tk_ItemPointProc (Tk_Canvas canvas, Tk_Item *itemPtr, double *pointPtr);
typedef int Tk_ItemAreaProc (Tk_Canvas canvas, Tk_Item *itemPtr, double *rectPtr);
typedef int Tk_ItemPostscriptProc (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Item *itemPtr, int prepass);
typedef void Tk_ItemScaleProc (Tk_Canvas canvas, Tk_Item *itemPtr, double originX, double originY, double scaleX, double scaleY);
typedef void Tk_ItemTranslateProc (Tk_Canvas canvas, Tk_Item *itemPtr, double deltaX, double deltaY);
typedef int Tk_ItemIndexProc (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Item *itemPtr, char *indexString, int *indexPtr);
typedef void Tk_ItemCursorProc (Tk_Canvas canvas, Tk_Item *itemPtr, int index);
typedef int Tk_ItemSelectionProc (Tk_Canvas canvas, Tk_Item *itemPtr, int offset, char *buffer, int maxBytes);
typedef void Tk_ItemInsertProc (Tk_Canvas canvas, Tk_Item *itemPtr, int beforeThis, char *string);
typedef void Tk_ItemDCharsProc (Tk_Canvas canvas, Tk_Item *itemPtr, int first, int last);
typedef struct Tk_ItemType {
    char *name;
    int itemSize;
    Tk_ItemCreateProc *createProc;
    Tk_ConfigSpec *configSpecs;
    Tk_ItemConfigureProc *configProc;
    Tk_ItemCoordProc *coordProc;
    Tk_ItemDeleteProc *deleteProc;
    Tk_ItemDisplayProc *displayProc;
    int alwaysRedraw;
    Tk_ItemPointProc *pointProc;
    Tk_ItemAreaProc *areaProc;
    Tk_ItemPostscriptProc *postscriptProc;
    Tk_ItemScaleProc *scaleProc;
    Tk_ItemTranslateProc *translateProc;
    Tk_ItemIndexProc *indexProc;
    Tk_ItemCursorProc *icursorProc;
    Tk_ItemSelectionProc *selectionProc;
    Tk_ItemInsertProc *insertProc;
    Tk_ItemDCharsProc *dCharsProc;
    struct Tk_ItemType *nextPtr;
    char *reserved1;
    int reserved2;
    char *reserved3;
    char *reserved4;
} Tk_ItemType;
typedef struct Tk_CanvasTextInfo {
    Tk_3DBorder selBorder;
    int selBorderWidth;
    XColor *selFgColorPtr;
    Tk_Item *selItemPtr;
    int selectFirst;
    int selectLast;
    Tk_Item *anchorItemPtr;
    int selectAnchor;
    Tk_3DBorder insertBorder;
    int insertWidth;
    int insertBorderWidth;
    Tk_Item *focusItemPtr;
    int gotFocus;
    int cursorOn;
} Tk_CanvasTextInfo;
typedef struct Tk_Dash {
    int number;
    union {
 char *pt;
 char array[sizeof(char *)];
    } pattern;
} Tk_Dash;
typedef struct Tk_TSOffset {
    int flags;
    int xoffset;
    int yoffset;
} Tk_TSOffset;
#define TK_OFFSET_INDEX 1
#define TK_OFFSET_RELATIVE 2
#define TK_OFFSET_LEFT 4
#define TK_OFFSET_CENTER 8
#define TK_OFFSET_RIGHT 16
#define TK_OFFSET_TOP 32
#define TK_OFFSET_MIDDLE 64
#define TK_OFFSET_BOTTOM 128
typedef struct Tk_Outline {
    GC gc;
    double width;
    double activeWidth;
    double disabledWidth;
    int offset;
    Tk_Dash dash;
    Tk_Dash activeDash;
    Tk_Dash disabledDash;
    void *reserved1;
    void *reserved2;
    void *reserved3;
    Tk_TSOffset tsoffset;
    XColor *color;
    XColor *activeColor;
    XColor *disabledColor;
    Pixmap stipple;
    Pixmap activeStipple;
    Pixmap disabledStipple;
} Tk_Outline;
typedef struct Tk_ImageType Tk_ImageType;
typedef int (Tk_ImageCreateProc) (Tcl_Interp *interp, char *name, int objc, Tcl_Obj *const objv[], Tk_ImageType *typePtr, Tk_ImageMaster master, ClientData *masterDataPtr);
typedef ClientData (Tk_ImageGetProc) (Tk_Window tkwin, ClientData masterData);
typedef void (Tk_ImageDisplayProc) (ClientData instanceData, Display *display, Drawable drawable, int imageX, int imageY, int width, int height, int drawableX, int drawableY);
typedef void (Tk_ImageFreeProc) (ClientData instanceData, Display *display);
typedef void (Tk_ImageDeleteProc) (ClientData masterData);
typedef void (Tk_ImageChangedProc) (ClientData clientData, int x, int y, int width, int height, int imageWidth, int imageHeight);
typedef int (Tk_ImagePostscriptProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psinfo, int x, int y, int width, int height, int prepass);
struct Tk_ImageType {
    char *name;
    Tk_ImageCreateProc *createProc;
    Tk_ImageGetProc *getProc;
    Tk_ImageDisplayProc *displayProc;
    Tk_ImageFreeProc *freeProc;
    Tk_ImageDeleteProc *deleteProc;
    Tk_ImagePostscriptProc *postscriptProc;
    struct Tk_ImageType *nextPtr;
    char *reserved;
};
typedef void *Tk_PhotoHandle;
typedef struct Tk_PhotoImageBlock {
    unsigned char *pixelPtr;
    int width;
    int height;
    int pitch;
    int pixelSize;
    int offset[4];
} Tk_PhotoImageBlock;
#define TK_PHOTO_COMPOSITE_OVERLAY 0
#define TK_PHOTO_COMPOSITE_SET 1
typedef struct Tk_PhotoImageFormat Tk_PhotoImageFormat;
typedef int (Tk_ImageFileMatchProc) (Tcl_Channel chan, const char *fileName, Tcl_Obj *format, int *widthPtr, int *heightPtr, Tcl_Interp *interp);
typedef int (Tk_ImageStringMatchProc) (Tcl_Obj *dataObj, Tcl_Obj *format, int *widthPtr, int *heightPtr, Tcl_Interp *interp);
typedef int (Tk_ImageFileReadProc) (Tcl_Interp *interp, Tcl_Channel chan, const char *fileName, Tcl_Obj *format, Tk_PhotoHandle imageHandle, int destX, int destY, int width, int height, int srcX, int srcY);
typedef int (Tk_ImageStringReadProc) (Tcl_Interp *interp, Tcl_Obj *dataObj, Tcl_Obj *format, Tk_PhotoHandle imageHandle, int destX, int destY, int width, int height, int srcX, int srcY);
typedef int (Tk_ImageFileWriteProc) (Tcl_Interp *interp, const char *fileName, Tcl_Obj *format, Tk_PhotoImageBlock *blockPtr);
typedef int (Tk_ImageStringWriteProc) (Tcl_Interp *interp, Tcl_Obj *format, Tk_PhotoImageBlock *blockPtr);
struct Tk_PhotoImageFormat {
    char *name;
    Tk_ImageFileMatchProc *fileMatchProc;
    Tk_ImageStringMatchProc *stringMatchProc;
    Tk_ImageFileReadProc *fileReadProc;
    Tk_ImageStringReadProc *stringReadProc;
    Tk_ImageFileWriteProc *fileWriteProc;
    Tk_ImageStringWriteProc *stringWriteProc;
    struct Tk_PhotoImageFormat *nextPtr;
};
#define TK_STYLE_VERSION_1 0x1
#define TK_STYLE_VERSION TK_STYLE_VERSION_1
typedef void (Tk_GetElementSizeProc) (ClientData clientData, char *recordPtr, const Tk_OptionSpec **optionsPtr, Tk_Window tkwin, int width, int height, int inner, int *widthPtr, int *heightPtr);
typedef void (Tk_GetElementBoxProc) (ClientData clientData, char *recordPtr, const Tk_OptionSpec **optionsPtr, Tk_Window tkwin, int x, int y, int width, int height, int inner, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr);
typedef int (Tk_GetElementBorderWidthProc) (ClientData clientData, char *recordPtr, const Tk_OptionSpec **optionsPtr, Tk_Window tkwin);
typedef void (Tk_DrawElementProc) (ClientData clientData, char *recordPtr, const Tk_OptionSpec **optionsPtr, Tk_Window tkwin, Drawable d, int x, int y, int width, int height, int state);
typedef struct Tk_ElementOptionSpec {
    char *name;
    Tk_OptionType type;
} Tk_ElementOptionSpec;
typedef struct Tk_ElementSpec {
    int version;
    char *name;
    Tk_ElementOptionSpec *options;
    Tk_GetElementSizeProc *getSize;
    Tk_GetElementBoxProc *getBox;
    Tk_GetElementBorderWidthProc *getBorderWidth;
    Tk_DrawElementProc *draw;
} Tk_ElementSpec;
#define TK_ELEMENT_STATE_ACTIVE 1<<0
#define TK_ELEMENT_STATE_DISABLED 1<<1
#define TK_ELEMENT_STATE_FOCUS 1<<2
#define TK_ELEMENT_STATE_PRESSED 1<<3
#define TK_READABLE TCL_READABLE
#define TK_WRITABLE TCL_WRITABLE
#define TK_EXCEPTION TCL_EXCEPTION
#define TK_DONT_WAIT TCL_DONT_WAIT
#define TK_X_EVENTS TCL_WINDOW_EVENTS
#define TK_WINDOW_EVENTS TCL_WINDOW_EVENTS
#define TK_FILE_EVENTS TCL_FILE_EVENTS
#define TK_TIMER_EVENTS TCL_TIMER_EVENTS
#define TK_IDLE_EVENTS TCL_IDLE_EVENTS
#define TK_ALL_EVENTS TCL_ALL_EVENTS
#define Tk_IdleProc Tcl_IdleProc
#define Tk_FileProc Tcl_FileProc
#define Tk_TimerProc Tcl_TimerProc
#define Tk_TimerToken Tcl_TimerToken
#define Tk_BackgroundError Tcl_BackgroundError
#define Tk_CancelIdleCall Tcl_CancelIdleCall
#define Tk_CreateFileHandler Tcl_CreateFileHandler
#define Tk_CreateTimerHandler Tcl_CreateTimerHandler
#define Tk_DeleteFileHandler Tcl_DeleteFileHandler
#define Tk_DeleteTimerHandler Tcl_DeleteTimerHandler
#define Tk_DoOneEvent Tcl_DoOneEvent
#define Tk_DoWhenIdle Tcl_DoWhenIdle
#define Tk_Sleep Tcl_Sleep
#define Tk_EventuallyFree Tcl_EventuallyFree
#define Tk_FreeProc Tcl_FreeProc
#define Tk_Preserve Tcl_Preserve
#define Tk_Release Tcl_Release
#define Tk_Main(argc,argv,proc) Tk_MainEx(argc, argv, proc, Tcl_CreateInterp())
const char * Tk_InitStubs (Tcl_Interp *interp, const char *version, int exact);
extern const char * Tk_PkgInitStubsCheck (Tcl_Interp *interp, const char *version, int exact);
#define Tk_InitStubs(interp,version,exact) Tk_PkgInitStubsCheck(interp, version, exact)
#define Tk_InitImageArgs(interp,argc,argv) 
typedef int (Tk_ErrorProc) (ClientData clientData, XErrorEvent *errEventPtr);
typedef void (Tk_EventProc) (ClientData clientData, XEvent *eventPtr);
typedef int (Tk_GenericProc) (ClientData clientData, XEvent *eventPtr);
typedef int (Tk_ClientMessageProc) (Tk_Window tkwin, XEvent *eventPtr);
typedef int (Tk_GetSelProc) (ClientData clientData, Tcl_Interp *interp, char *portion);
typedef void (Tk_LostSelProc) (ClientData clientData);
typedef Tk_RestrictAction (Tk_RestrictProc) ( ClientData clientData, XEvent *eventPtr);
typedef int (Tk_SelectionProc) (ClientData clientData, int offset, char *buffer, int maxBytes);
#define _TKDECLS 
extern void Tk_MainLoop(void);
extern XColor * Tk_3DBorderColor(Tk_3DBorder border);
extern GC Tk_3DBorderGC(Tk_Window tkwin, Tk_3DBorder border,
    int which);
extern void Tk_3DHorizontalBevel(Tk_Window tkwin,
    Drawable drawable, Tk_3DBorder border, int x,
    int y, int width, int height, int leftIn,
    int rightIn, int topBevel, int relief);
extern void Tk_3DVerticalBevel(Tk_Window tkwin,
    Drawable drawable, Tk_3DBorder border, int x,
    int y, int width, int height, int leftBevel,
    int relief);
extern void Tk_AddOption(Tk_Window tkwin, const char *name,
    const char *value, int priority);
extern void Tk_BindEvent(Tk_BindingTable bindingTable,
    XEvent *eventPtr, Tk_Window tkwin,
    int numObjects, ClientData *objectPtr);
extern void Tk_CanvasDrawableCoords(Tk_Canvas canvas, double x,
    double y, short *drawableXPtr,
    short *drawableYPtr);
extern void Tk_CanvasEventuallyRedraw(Tk_Canvas canvas, int x1,
    int y1, int x2, int y2);
extern int Tk_CanvasGetCoord(Tcl_Interp *interp,
    Tk_Canvas canvas, const char *str,
    double *doublePtr);
extern Tk_CanvasTextInfo * Tk_CanvasGetTextInfo(Tk_Canvas canvas);
extern int Tk_CanvasPsBitmap(Tcl_Interp *interp,
    Tk_Canvas canvas, Pixmap bitmap, int x,
    int y, int width, int height);
extern int Tk_CanvasPsColor(Tcl_Interp *interp,
    Tk_Canvas canvas, XColor *colorPtr);
extern int Tk_CanvasPsFont(Tcl_Interp *interp, Tk_Canvas canvas,
    Tk_Font font);
extern void Tk_CanvasPsPath(Tcl_Interp *interp, Tk_Canvas canvas,
    double *coordPtr, int numPoints);
extern int Tk_CanvasPsStipple(Tcl_Interp *interp,
    Tk_Canvas canvas, Pixmap bitmap);
extern double Tk_CanvasPsY(Tk_Canvas canvas, double y);
extern void Tk_CanvasSetStippleOrigin(Tk_Canvas canvas, GC gc);
extern int Tk_CanvasTagsParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * Tk_CanvasTagsPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern Tk_Window Tk_CanvasTkwin(Tk_Canvas canvas);
extern void Tk_CanvasWindowCoords(Tk_Canvas canvas, double x,
    double y, short *screenXPtr,
    short *screenYPtr);
extern void Tk_ChangeWindowAttributes(Tk_Window tkwin,
    unsigned long valueMask,
    XSetWindowAttributes *attsPtr);
extern int Tk_CharBbox(Tk_TextLayout layout, int index,
    int *xPtr, int *yPtr, int *widthPtr,
    int *heightPtr);
extern void Tk_ClearSelection(Tk_Window tkwin, Atom selection);
extern int Tk_ClipboardAppend(Tcl_Interp *interp,
    Tk_Window tkwin, Atom target, Atom format,
    char *buffer);
extern int Tk_ClipboardClear(Tcl_Interp *interp,
    Tk_Window tkwin);
extern int Tk_ConfigureInfo(Tcl_Interp *interp, Tk_Window tkwin,
    Tk_ConfigSpec *specs, char *widgRec,
    const char *argvName, int flags);
extern int Tk_ConfigureValue(Tcl_Interp *interp,
    Tk_Window tkwin, Tk_ConfigSpec *specs,
    char *widgRec, const char *argvName,
    int flags);
extern int Tk_ConfigureWidget(Tcl_Interp *interp,
    Tk_Window tkwin, Tk_ConfigSpec *specs,
    int argc, const char **argv, char *widgRec,
    int flags);
extern void Tk_ConfigureWindow(Tk_Window tkwin,
    unsigned int valueMask,
    XWindowChanges *valuePtr);
extern Tk_TextLayout Tk_ComputeTextLayout(Tk_Font font, const char *str,
    int numChars, int wrapLength,
    Tk_Justify justify, int flags, int *widthPtr,
    int *heightPtr);
extern Tk_Window Tk_CoordsToWindow(int rootX, int rootY,
    Tk_Window tkwin);
extern unsigned long Tk_CreateBinding(Tcl_Interp *interp,
    Tk_BindingTable bindingTable,
    ClientData object, const char *eventStr,
    const char *command, int append);
extern Tk_BindingTable Tk_CreateBindingTable(Tcl_Interp *interp);
extern Tk_ErrorHandler Tk_CreateErrorHandler(Display *display, int errNum,
    int request, int minorCode,
    Tk_ErrorProc *errorProc,
    ClientData clientData);
extern void Tk_CreateEventHandler(Tk_Window token,
    unsigned long mask, Tk_EventProc *proc,
    ClientData clientData);
extern void Tk_CreateGenericHandler(Tk_GenericProc *proc,
    ClientData clientData);
extern void Tk_CreateImageType(Tk_ImageType *typePtr);
extern void Tk_CreateItemType(Tk_ItemType *typePtr);
extern void Tk_CreatePhotoImageFormat(
    Tk_PhotoImageFormat *formatPtr);
extern void Tk_CreateSelHandler(Tk_Window tkwin, Atom selection,
    Atom target, Tk_SelectionProc *proc,
    ClientData clientData, Atom format);
extern Tk_Window Tk_CreateWindow(Tcl_Interp *interp, Tk_Window parent,
    const char *name, const char *screenName);
extern Tk_Window Tk_CreateWindowFromPath(Tcl_Interp *interp,
    Tk_Window tkwin, const char *pathName,
    const char *screenName);
extern int Tk_DefineBitmap(Tcl_Interp *interp, const char *name,
    const char *source, int width, int height);
extern void Tk_DefineCursor(Tk_Window window, Tk_Cursor cursor);
extern void Tk_DeleteAllBindings(Tk_BindingTable bindingTable,
    ClientData object);
extern int Tk_DeleteBinding(Tcl_Interp *interp,
    Tk_BindingTable bindingTable,
    ClientData object, const char *eventStr);
extern void Tk_DeleteBindingTable(Tk_BindingTable bindingTable);
extern void Tk_DeleteErrorHandler(Tk_ErrorHandler handler);
extern void Tk_DeleteEventHandler(Tk_Window token,
    unsigned long mask, Tk_EventProc *proc,
    ClientData clientData);
extern void Tk_DeleteGenericHandler(Tk_GenericProc *proc,
    ClientData clientData);
extern void Tk_DeleteImage(Tcl_Interp *interp, const char *name);
extern void Tk_DeleteSelHandler(Tk_Window tkwin, Atom selection,
    Atom target);
extern void Tk_DestroyWindow(Tk_Window tkwin);
extern const char * Tk_DisplayName(Tk_Window tkwin);
extern int Tk_DistanceToTextLayout(Tk_TextLayout layout, int x,
    int y);
extern void Tk_Draw3DPolygon(Tk_Window tkwin, Drawable drawable,
    Tk_3DBorder border, XPoint *pointPtr,
    int numPoints, int borderWidth,
    int leftRelief);
extern void Tk_Draw3DRectangle(Tk_Window tkwin,
    Drawable drawable, Tk_3DBorder border, int x,
    int y, int width, int height,
    int borderWidth, int relief);
extern void Tk_DrawChars(Display *display, Drawable drawable,
    GC gc, Tk_Font tkfont, const char *source,
    int numBytes, int x, int y);
extern void Tk_DrawFocusHighlight(Tk_Window tkwin, GC gc,
    int width, Drawable drawable);
extern void Tk_DrawTextLayout(Display *display,
    Drawable drawable, GC gc,
    Tk_TextLayout layout, int x, int y,
    int firstChar, int lastChar);
extern void Tk_Fill3DPolygon(Tk_Window tkwin, Drawable drawable,
    Tk_3DBorder border, XPoint *pointPtr,
    int numPoints, int borderWidth,
    int leftRelief);
extern void Tk_Fill3DRectangle(Tk_Window tkwin,
    Drawable drawable, Tk_3DBorder border, int x,
    int y, int width, int height,
    int borderWidth, int relief);
extern Tk_PhotoHandle Tk_FindPhoto(Tcl_Interp *interp,
    const char *imageName);
extern Font Tk_FontId(Tk_Font font);
extern void Tk_Free3DBorder(Tk_3DBorder border);
extern void Tk_FreeBitmap(Display *display, Pixmap bitmap);
extern void Tk_FreeColor(XColor *colorPtr);
extern void Tk_FreeColormap(Display *display, Colormap colormap);
extern void Tk_FreeCursor(Display *display, Tk_Cursor cursor);
extern void Tk_FreeFont(Tk_Font f);
extern void Tk_FreeGC(Display *display, GC gc);
extern void Tk_FreeImage(Tk_Image image);
extern void Tk_FreeOptions(Tk_ConfigSpec *specs, char *widgRec,
    Display *display, int needFlags);
extern void Tk_FreePixmap(Display *display, Pixmap pixmap);
extern void Tk_FreeTextLayout(Tk_TextLayout textLayout);
extern void Tk_FreeXId(Display *display, XID xid);
extern GC Tk_GCForColor(XColor *colorPtr, Drawable drawable);
extern void Tk_GeometryRequest(Tk_Window tkwin, int reqWidth,
    int reqHeight);
extern Tk_3DBorder Tk_Get3DBorder(Tcl_Interp *interp, Tk_Window tkwin,
    Tk_Uid colorName);
extern void Tk_GetAllBindings(Tcl_Interp *interp,
    Tk_BindingTable bindingTable,
    ClientData object);
extern int Tk_GetAnchor(Tcl_Interp *interp, const char *str,
    Tk_Anchor *anchorPtr);
extern const char * Tk_GetAtomName(Tk_Window tkwin, Atom atom);
extern const char * Tk_GetBinding(Tcl_Interp *interp,
    Tk_BindingTable bindingTable,
    ClientData object, const char *eventStr);
extern Pixmap Tk_GetBitmap(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str);
extern Pixmap Tk_GetBitmapFromData(Tcl_Interp *interp,
    Tk_Window tkwin, const char *source,
    int width, int height);
extern int Tk_GetCapStyle(Tcl_Interp *interp, const char *str,
    int *capPtr);
extern XColor * Tk_GetColor(Tcl_Interp *interp, Tk_Window tkwin,
    Tk_Uid name);
extern XColor * Tk_GetColorByValue(Tk_Window tkwin, XColor *colorPtr);
extern Colormap Tk_GetColormap(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str);
extern Tk_Cursor Tk_GetCursor(Tcl_Interp *interp, Tk_Window tkwin,
    Tk_Uid str);
extern Tk_Cursor Tk_GetCursorFromData(Tcl_Interp *interp,
    Tk_Window tkwin, const char *source,
    const char *mask, int width, int height,
    int xHot, int yHot, Tk_Uid fg, Tk_Uid bg);
extern Tk_Font Tk_GetFont(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str);
extern Tk_Font Tk_GetFontFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern void Tk_GetFontMetrics(Tk_Font font,
    Tk_FontMetrics *fmPtr);
extern GC Tk_GetGC(Tk_Window tkwin, unsigned long valueMask,
    XGCValues *valuePtr);
extern Tk_Image Tk_GetImage(Tcl_Interp *interp, Tk_Window tkwin,
    const char *name,
    Tk_ImageChangedProc *changeProc,
    ClientData clientData);
extern ClientData Tk_GetImageMasterData(Tcl_Interp *interp,
    const char *name, Tk_ImageType **typePtrPtr);
extern Tk_ItemType * Tk_GetItemTypes(void);
extern int Tk_GetJoinStyle(Tcl_Interp *interp, const char *str,
    int *joinPtr);
extern int Tk_GetJustify(Tcl_Interp *interp, const char *str,
    Tk_Justify *justifyPtr);
extern int Tk_GetNumMainWindows(void);
extern Tk_Uid Tk_GetOption(Tk_Window tkwin, const char *name,
    const char *className);
extern int Tk_GetPixels(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str, int *intPtr);
extern Pixmap Tk_GetPixmap(Display *display, Drawable d, int width,
    int height, int depth);
extern int Tk_GetRelief(Tcl_Interp *interp, const char *name,
    int *reliefPtr);
extern void Tk_GetRootCoords(Tk_Window tkwin, int *xPtr,
    int *yPtr);
extern int Tk_GetScrollInfo(Tcl_Interp *interp, int argc,
    const char **argv, double *dblPtr,
    int *intPtr);
extern int Tk_GetScreenMM(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str, double *doublePtr);
extern int Tk_GetSelection(Tcl_Interp *interp, Tk_Window tkwin,
    Atom selection, Atom target,
    Tk_GetSelProc *proc, ClientData clientData);
extern Tk_Uid Tk_GetUid(const char *str);
extern Visual * Tk_GetVisual(Tcl_Interp *interp, Tk_Window tkwin,
    const char *str, int *depthPtr,
    Colormap *colormapPtr);
extern void Tk_GetVRootGeometry(Tk_Window tkwin, int *xPtr,
    int *yPtr, int *widthPtr, int *heightPtr);
extern int Tk_Grab(Tcl_Interp *interp, Tk_Window tkwin,
    int grabGlobal);
extern void Tk_HandleEvent(XEvent *eventPtr);
extern Tk_Window Tk_IdToWindow(Display *display, Window window);
extern void Tk_ImageChanged(Tk_ImageMaster master, int x, int y,
    int width, int height, int imageWidth,
    int imageHeight);
extern int Tk_Init(Tcl_Interp *interp);
extern Atom Tk_InternAtom(Tk_Window tkwin, const char *name);
extern int Tk_IntersectTextLayout(Tk_TextLayout layout, int x,
    int y, int width, int height);
extern void Tk_MaintainGeometry(Tk_Window slave,
    Tk_Window master, int x, int y, int width,
    int height);
extern Tk_Window Tk_MainWindow(Tcl_Interp *interp);
extern void Tk_MakeWindowExist(Tk_Window tkwin);
extern void Tk_ManageGeometry(Tk_Window tkwin,
    const Tk_GeomMgr *mgrPtr,
    ClientData clientData);
extern void Tk_MapWindow(Tk_Window tkwin);
extern int Tk_MeasureChars(Tk_Font tkfont, const char *source,
    int numBytes, int maxPixels, int flags,
    int *lengthPtr);
extern void Tk_MoveResizeWindow(Tk_Window tkwin, int x, int y,
    int width, int height);
extern void Tk_MoveWindow(Tk_Window tkwin, int x, int y);
extern void Tk_MoveToplevelWindow(Tk_Window tkwin, int x, int y);
extern const char * Tk_NameOf3DBorder(Tk_3DBorder border);
extern const char * Tk_NameOfAnchor(Tk_Anchor anchor);
extern const char * Tk_NameOfBitmap(Display *display, Pixmap bitmap);
extern const char * Tk_NameOfCapStyle(int cap);
extern const char * Tk_NameOfColor(XColor *colorPtr);
extern const char * Tk_NameOfCursor(Display *display,
    Tk_Cursor cursor);
extern const char * Tk_NameOfFont(Tk_Font font);
extern const char * Tk_NameOfImage(Tk_ImageMaster imageMaster);
extern const char * Tk_NameOfJoinStyle(int join);
extern const char * Tk_NameOfJustify(Tk_Justify justify);
extern const char * Tk_NameOfRelief(int relief);
extern Tk_Window Tk_NameToWindow(Tcl_Interp *interp,
    const char *pathName, Tk_Window tkwin);
extern void Tk_OwnSelection(Tk_Window tkwin, Atom selection,
    Tk_LostSelProc *proc, ClientData clientData);
extern int Tk_ParseArgv(Tcl_Interp *interp, Tk_Window tkwin,
    int *argcPtr, const char **argv,
    Tk_ArgvInfo *argTable, int flags);
extern void Tk_PhotoPutBlock_NoComposite(Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height);
extern void Tk_PhotoPutZoomedBlock_NoComposite(
    Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height, int zoomX, int zoomY,
    int subsampleX, int subsampleY);
extern int Tk_PhotoGetImage(Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr);
extern void Tk_PhotoBlank(Tk_PhotoHandle handle);
extern void Tk_PhotoExpand_Panic(Tk_PhotoHandle handle,
    int width, int height);
extern void Tk_PhotoGetSize(Tk_PhotoHandle handle, int *widthPtr,
    int *heightPtr);
extern void Tk_PhotoSetSize_Panic(Tk_PhotoHandle handle,
    int width, int height);
extern int Tk_PointToChar(Tk_TextLayout layout, int x, int y);
extern int Tk_PostscriptFontName(Tk_Font tkfont,
    Tcl_DString *dsPtr);
extern void Tk_PreserveColormap(Display *display,
    Colormap colormap);
extern void Tk_QueueWindowEvent(XEvent *eventPtr,
    Tcl_QueuePosition position);
extern void Tk_RedrawImage(Tk_Image image, int imageX,
    int imageY, int width, int height,
    Drawable drawable, int drawableX,
    int drawableY);
extern void Tk_ResizeWindow(Tk_Window tkwin, int width,
    int height);
extern int Tk_RestackWindow(Tk_Window tkwin, int aboveBelow,
    Tk_Window other);
extern Tk_RestrictProc * Tk_RestrictEvents(Tk_RestrictProc *proc,
    ClientData arg, ClientData *prevArgPtr);
extern int Tk_SafeInit(Tcl_Interp *interp);
extern const char * Tk_SetAppName(Tk_Window tkwin, const char *name);
extern void Tk_SetBackgroundFromBorder(Tk_Window tkwin,
    Tk_3DBorder border);
extern void Tk_SetClass(Tk_Window tkwin, const char *className);
extern void Tk_SetGrid(Tk_Window tkwin, int reqWidth,
    int reqHeight, int gridWidth, int gridHeight);
extern void Tk_SetInternalBorder(Tk_Window tkwin, int width);
extern void Tk_SetWindowBackground(Tk_Window tkwin,
    unsigned long pixel);
extern void Tk_SetWindowBackgroundPixmap(Tk_Window tkwin,
    Pixmap pixmap);
extern void Tk_SetWindowBorder(Tk_Window tkwin,
    unsigned long pixel);
extern void Tk_SetWindowBorderWidth(Tk_Window tkwin, int width);
extern void Tk_SetWindowBorderPixmap(Tk_Window tkwin,
    Pixmap pixmap);
extern void Tk_SetWindowColormap(Tk_Window tkwin,
    Colormap colormap);
extern int Tk_SetWindowVisual(Tk_Window tkwin, Visual *visual,
    int depth, Colormap colormap);
extern void Tk_SizeOfBitmap(Display *display, Pixmap bitmap,
    int *widthPtr, int *heightPtr);
extern void Tk_SizeOfImage(Tk_Image image, int *widthPtr,
    int *heightPtr);
extern int Tk_StrictMotif(Tk_Window tkwin);
extern void Tk_TextLayoutToPostscript(Tcl_Interp *interp,
    Tk_TextLayout layout);
extern int Tk_TextWidth(Tk_Font font, const char *str,
    int numBytes);
extern void Tk_UndefineCursor(Tk_Window window);
extern void Tk_UnderlineChars(Display *display,
    Drawable drawable, GC gc, Tk_Font tkfont,
    const char *source, int x, int y,
    int firstByte, int lastByte);
extern void Tk_UnderlineTextLayout(Display *display,
    Drawable drawable, GC gc,
    Tk_TextLayout layout, int x, int y,
    int underline);
extern void Tk_Ungrab(Tk_Window tkwin);
extern void Tk_UnmaintainGeometry(Tk_Window slave,
    Tk_Window master);
extern void Tk_UnmapWindow(Tk_Window tkwin);
extern void Tk_UnsetGrid(Tk_Window tkwin);
extern void Tk_UpdatePointer(Tk_Window tkwin, int x, int y,
    int state);
extern Pixmap Tk_AllocBitmapFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_3DBorder Tk_Alloc3DBorderFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr);
extern XColor * Tk_AllocColorFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_Cursor Tk_AllocCursorFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_Font Tk_AllocFontFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_OptionTable Tk_CreateOptionTable(Tcl_Interp *interp,
    const Tk_OptionSpec *templatePtr);
extern void Tk_DeleteOptionTable(Tk_OptionTable optionTable);
extern void Tk_Free3DBorderFromObj(Tk_Window tkwin,
    Tcl_Obj *objPtr);
extern void Tk_FreeBitmapFromObj(Tk_Window tkwin,
    Tcl_Obj *objPtr);
extern void Tk_FreeColorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern void Tk_FreeConfigOptions(char *recordPtr,
    Tk_OptionTable optionToken, Tk_Window tkwin);
extern void Tk_FreeSavedOptions(Tk_SavedOptions *savePtr);
extern void Tk_FreeCursorFromObj(Tk_Window tkwin,
    Tcl_Obj *objPtr);
extern void Tk_FreeFontFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_3DBorder Tk_Get3DBorderFromObj(Tk_Window tkwin,
    Tcl_Obj *objPtr);
extern int Tk_GetAnchorFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, Tk_Anchor *anchorPtr);
extern Pixmap Tk_GetBitmapFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern XColor * Tk_GetColorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tk_Cursor Tk_GetCursorFromObj(Tk_Window tkwin, Tcl_Obj *objPtr);
extern Tcl_Obj * Tk_GetOptionInfo(Tcl_Interp *interp, char *recordPtr,
    Tk_OptionTable optionTable, Tcl_Obj *namePtr,
    Tk_Window tkwin);
extern Tcl_Obj * Tk_GetOptionValue(Tcl_Interp *interp,
    char *recordPtr, Tk_OptionTable optionTable,
    Tcl_Obj *namePtr, Tk_Window tkwin);
extern int Tk_GetJustifyFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, Tk_Justify *justifyPtr);
extern int Tk_GetMMFromObj(Tcl_Interp *interp, Tk_Window tkwin,
    Tcl_Obj *objPtr, double *doublePtr);
extern int Tk_GetPixelsFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr,
    int *intPtr);
extern int Tk_GetReliefFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr, int *resultPtr);
extern int Tk_GetScrollInfoObj(Tcl_Interp *interp, int objc,
    Tcl_Obj *const objv[], double *dblPtr,
    int *intPtr);
extern int Tk_InitOptions(Tcl_Interp *interp, char *recordPtr,
    Tk_OptionTable optionToken, Tk_Window tkwin);
extern void Tk_MainEx(int argc, char **argv,
    Tcl_AppInitProc *appInitProc,
    Tcl_Interp *interp);
extern void Tk_RestoreSavedOptions(Tk_SavedOptions *savePtr);
extern int Tk_SetOptions(Tcl_Interp *interp, char *recordPtr,
    Tk_OptionTable optionTable, int objc,
    Tcl_Obj *const objv[], Tk_Window tkwin,
    Tk_SavedOptions *savePtr, int *maskPtr);
extern void Tk_InitConsoleChannels(Tcl_Interp *interp);
extern int Tk_CreateConsoleWindow(Tcl_Interp *interp);
extern void Tk_CreateSmoothMethod(Tcl_Interp *interp,
    Tk_SmoothMethod *method);
extern int Tk_GetDash(Tcl_Interp *interp, const char *value,
    Tk_Dash *dash);
extern void Tk_CreateOutline(Tk_Outline *outline);
extern void Tk_DeleteOutline(Display *display,
    Tk_Outline *outline);
extern int Tk_ConfigOutlineGC(XGCValues *gcValues,
    Tk_Canvas canvas, Tk_Item *item,
    Tk_Outline *outline);
extern int Tk_ChangeOutlineGC(Tk_Canvas canvas, Tk_Item *item,
    Tk_Outline *outline);
extern int Tk_ResetOutlineGC(Tk_Canvas canvas, Tk_Item *item,
    Tk_Outline *outline);
extern int Tk_CanvasPsOutline(Tk_Canvas canvas, Tk_Item *item,
    Tk_Outline *outline);
extern void Tk_SetTSOrigin(Tk_Window tkwin, GC gc, int x, int y);
extern int Tk_CanvasGetCoordFromObj(Tcl_Interp *interp,
    Tk_Canvas canvas, Tcl_Obj *obj,
    double *doublePtr);
extern void Tk_CanvasSetOffset(Tk_Canvas canvas, GC gc,
    Tk_TSOffset *offset);
extern void Tk_DitherPhoto(Tk_PhotoHandle handle, int x, int y,
    int width, int height);
extern int Tk_PostscriptBitmap(Tcl_Interp *interp,
    Tk_Window tkwin, Tk_PostscriptInfo psInfo,
    Pixmap bitmap, int startX, int startY,
    int width, int height);
extern int Tk_PostscriptColor(Tcl_Interp *interp,
    Tk_PostscriptInfo psInfo, XColor *colorPtr);
extern int Tk_PostscriptFont(Tcl_Interp *interp,
    Tk_PostscriptInfo psInfo, Tk_Font font);
extern int Tk_PostscriptImage(Tk_Image image,
    Tcl_Interp *interp, Tk_Window tkwin,
    Tk_PostscriptInfo psinfo, int x, int y,
    int width, int height, int prepass);
extern void Tk_PostscriptPath(Tcl_Interp *interp,
    Tk_PostscriptInfo psInfo, double *coordPtr,
    int numPoints);
extern int Tk_PostscriptStipple(Tcl_Interp *interp,
    Tk_Window tkwin, Tk_PostscriptInfo psInfo,
    Pixmap bitmap);
extern double Tk_PostscriptY(double y, Tk_PostscriptInfo psInfo);
extern int Tk_PostscriptPhoto(Tcl_Interp *interp,
    Tk_PhotoImageBlock *blockPtr,
    Tk_PostscriptInfo psInfo, int width,
    int height);
extern void Tk_CreateClientMessageHandler(
    Tk_ClientMessageProc *proc);
extern void Tk_DeleteClientMessageHandler(
    Tk_ClientMessageProc *proc);
extern Tk_Window Tk_CreateAnonymousWindow(Tcl_Interp *interp,
    Tk_Window parent, const char *screenName);
extern void Tk_SetClassProcs(Tk_Window tkwin,
    Tk_ClassProcs *procs,
    ClientData instanceData);
extern void Tk_SetInternalBorderEx(Tk_Window tkwin, int left,
    int right, int top, int bottom);
extern void Tk_SetMinimumRequestSize(Tk_Window tkwin,
    int minWidth, int minHeight);
extern void Tk_SetCaretPos(Tk_Window tkwin, int x, int y,
    int height);
extern void Tk_PhotoPutBlock_Panic(Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height, int compRule);
extern void Tk_PhotoPutZoomedBlock_Panic(Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height, int zoomX, int zoomY,
    int subsampleX, int subsampleY, int compRule);
extern int Tk_CollapseMotionEvents(Display *display,
    int collapse);
extern Tk_StyleEngine Tk_RegisterStyleEngine(const char *name,
    Tk_StyleEngine parent);
extern Tk_StyleEngine Tk_GetStyleEngine(const char *name);
extern int Tk_RegisterStyledElement(Tk_StyleEngine engine,
    Tk_ElementSpec *templatePtr);
extern int Tk_GetElementId(const char *name);
extern Tk_Style Tk_CreateStyle(const char *name,
    Tk_StyleEngine engine, ClientData clientData);
extern Tk_Style Tk_GetStyle(Tcl_Interp *interp, const char *name);
extern void Tk_FreeStyle(Tk_Style style);
extern const char * Tk_NameOfStyle(Tk_Style style);
extern Tk_Style Tk_AllocStyleFromObj(Tcl_Interp *interp,
    Tcl_Obj *objPtr);
extern Tk_Style Tk_GetStyleFromObj(Tcl_Obj *objPtr);
extern void Tk_FreeStyleFromObj(Tcl_Obj *objPtr);
extern Tk_StyledElement Tk_GetStyledElement(Tk_Style style, int elementId,
    Tk_OptionTable optionTable);
extern void Tk_GetElementSize(Tk_Style style,
    Tk_StyledElement element, char *recordPtr,
    Tk_Window tkwin, int width, int height,
    int inner, int *widthPtr, int *heightPtr);
extern void Tk_GetElementBox(Tk_Style style,
    Tk_StyledElement element, char *recordPtr,
    Tk_Window tkwin, int x, int y, int width,
    int height, int inner, int *xPtr, int *yPtr,
    int *widthPtr, int *heightPtr);
extern int Tk_GetElementBorderWidth(Tk_Style style,
    Tk_StyledElement element, char *recordPtr,
    Tk_Window tkwin);
extern void Tk_DrawElement(Tk_Style style,
    Tk_StyledElement element, char *recordPtr,
    Tk_Window tkwin, Drawable d, int x, int y,
    int width, int height, int state);
extern int Tk_PhotoExpand(Tcl_Interp *interp,
    Tk_PhotoHandle handle, int width, int height);
extern int Tk_PhotoPutBlock(Tcl_Interp *interp,
    Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height, int compRule);
extern int Tk_PhotoPutZoomedBlock(Tcl_Interp *interp,
    Tk_PhotoHandle handle,
    Tk_PhotoImageBlock *blockPtr, int x, int y,
    int width, int height, int zoomX, int zoomY,
    int subsampleX, int subsampleY, int compRule);
extern int Tk_PhotoSetSize(Tcl_Interp *interp,
    Tk_PhotoHandle handle, int width, int height);
extern long Tk_GetUserInactiveTime(Display *dpy);
extern void Tk_ResetUserInactiveTime(Display *dpy);
extern Tcl_Interp * Tk_Interp(Tk_Window tkwin);
extern void Tk_CreateOldImageType(Tk_ImageType *typePtr);
extern void Tk_CreateOldPhotoImageFormat(
    Tk_PhotoImageFormat *formatPtr);
typedef struct TkStubHooks {
    struct TkPlatStubs *tkPlatStubs;
    struct TkIntStubs *tkIntStubs;
    struct TkIntPlatStubs *tkIntPlatStubs;
    struct TkIntXlibStubs *tkIntXlibStubs;
} TkStubHooks;
typedef struct TkStubs {
    int magic;
    struct TkStubHooks *hooks;
    void (*tk_MainLoop) (void);
    XColor * (*tk_3DBorderColor) (Tk_3DBorder border);
    GC (*tk_3DBorderGC) (Tk_Window tkwin, Tk_3DBorder border, int which);
    void (*tk_3DHorizontalBevel) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height, int leftIn, int rightIn, int topBevel, int relief);
    void (*tk_3DVerticalBevel) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height, int leftBevel, int relief);
    void (*tk_AddOption) (Tk_Window tkwin, const char *name, const char *value, int priority);
    void (*tk_BindEvent) (Tk_BindingTable bindingTable, XEvent *eventPtr, Tk_Window tkwin, int numObjects, ClientData *objectPtr);
    void (*tk_CanvasDrawableCoords) (Tk_Canvas canvas, double x, double y, short *drawableXPtr, short *drawableYPtr);
    void (*tk_CanvasEventuallyRedraw) (Tk_Canvas canvas, int x1, int y1, int x2, int y2);
    int (*tk_CanvasGetCoord) (Tcl_Interp *interp, Tk_Canvas canvas, const char *str, double *doublePtr);
    Tk_CanvasTextInfo * (*tk_CanvasGetTextInfo) (Tk_Canvas canvas);
    int (*tk_CanvasPsBitmap) (Tcl_Interp *interp, Tk_Canvas canvas, Pixmap bitmap, int x, int y, int width, int height);
    int (*tk_CanvasPsColor) (Tcl_Interp *interp, Tk_Canvas canvas, XColor *colorPtr);
    int (*tk_CanvasPsFont) (Tcl_Interp *interp, Tk_Canvas canvas, Tk_Font font);
    void (*tk_CanvasPsPath) (Tcl_Interp *interp, Tk_Canvas canvas, double *coordPtr, int numPoints);
    int (*tk_CanvasPsStipple) (Tcl_Interp *interp, Tk_Canvas canvas, Pixmap bitmap);
    double (*tk_CanvasPsY) (Tk_Canvas canvas, double y);
    void (*tk_CanvasSetStippleOrigin) (Tk_Canvas canvas, GC gc);
    int (*tk_CanvasTagsParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tk_CanvasTagsPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    Tk_Window (*tk_CanvasTkwin) (Tk_Canvas canvas);
    void (*tk_CanvasWindowCoords) (Tk_Canvas canvas, double x, double y, short *screenXPtr, short *screenYPtr);
    void (*tk_ChangeWindowAttributes) (Tk_Window tkwin, unsigned long valueMask, XSetWindowAttributes *attsPtr);
    int (*tk_CharBbox) (Tk_TextLayout layout, int index, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr);
    void (*tk_ClearSelection) (Tk_Window tkwin, Atom selection);
    int (*tk_ClipboardAppend) (Tcl_Interp *interp, Tk_Window tkwin, Atom target, Atom format, char *buffer);
    int (*tk_ClipboardClear) (Tcl_Interp *interp, Tk_Window tkwin);
    int (*tk_ConfigureInfo) (Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, char *widgRec, const char *argvName, int flags);
    int (*tk_ConfigureValue) (Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, char *widgRec, const char *argvName, int flags);
    int (*tk_ConfigureWidget) (Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, int argc, const char **argv, char *widgRec, int flags);
    void (*tk_ConfigureWindow) (Tk_Window tkwin, unsigned int valueMask, XWindowChanges *valuePtr);
    Tk_TextLayout (*tk_ComputeTextLayout) (Tk_Font font, const char *str, int numChars, int wrapLength, Tk_Justify justify, int flags, int *widthPtr, int *heightPtr);
    Tk_Window (*tk_CoordsToWindow) (int rootX, int rootY, Tk_Window tkwin);
    unsigned long (*tk_CreateBinding) (Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr, const char *command, int append);
    Tk_BindingTable (*tk_CreateBindingTable) (Tcl_Interp *interp);
    Tk_ErrorHandler (*tk_CreateErrorHandler) (Display *display, int errNum, int request, int minorCode, Tk_ErrorProc *errorProc, ClientData clientData);
    void (*tk_CreateEventHandler) (Tk_Window token, unsigned long mask, Tk_EventProc *proc, ClientData clientData);
    void (*tk_CreateGenericHandler) (Tk_GenericProc *proc, ClientData clientData);
    void (*tk_CreateImageType) (Tk_ImageType *typePtr);
    void (*tk_CreateItemType) (Tk_ItemType *typePtr);
    void (*tk_CreatePhotoImageFormat) (Tk_PhotoImageFormat *formatPtr);
    void (*tk_CreateSelHandler) (Tk_Window tkwin, Atom selection, Atom target, Tk_SelectionProc *proc, ClientData clientData, Atom format);
    Tk_Window (*tk_CreateWindow) (Tcl_Interp *interp, Tk_Window parent, const char *name, const char *screenName);
    Tk_Window (*tk_CreateWindowFromPath) (Tcl_Interp *interp, Tk_Window tkwin, const char *pathName, const char *screenName);
    int (*tk_DefineBitmap) (Tcl_Interp *interp, const char *name, const char *source, int width, int height);
    void (*tk_DefineCursor) (Tk_Window window, Tk_Cursor cursor);
    void (*tk_DeleteAllBindings) (Tk_BindingTable bindingTable, ClientData object);
    int (*tk_DeleteBinding) (Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr);
    void (*tk_DeleteBindingTable) (Tk_BindingTable bindingTable);
    void (*tk_DeleteErrorHandler) (Tk_ErrorHandler handler);
    void (*tk_DeleteEventHandler) (Tk_Window token, unsigned long mask, Tk_EventProc *proc, ClientData clientData);
    void (*tk_DeleteGenericHandler) (Tk_GenericProc *proc, ClientData clientData);
    void (*tk_DeleteImage) (Tcl_Interp *interp, const char *name);
    void (*tk_DeleteSelHandler) (Tk_Window tkwin, Atom selection, Atom target);
    void (*tk_DestroyWindow) (Tk_Window tkwin);
    const char * (*tk_DisplayName) (Tk_Window tkwin);
    int (*tk_DistanceToTextLayout) (Tk_TextLayout layout, int x, int y);
    void (*tk_Draw3DPolygon) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, XPoint *pointPtr, int numPoints, int borderWidth, int leftRelief);
    void (*tk_Draw3DRectangle) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height, int borderWidth, int relief);
    void (*tk_DrawChars) (Display *display, Drawable drawable, GC gc, Tk_Font tkfont, const char *source, int numBytes, int x, int y);
    void (*tk_DrawFocusHighlight) (Tk_Window tkwin, GC gc, int width, Drawable drawable);
    void (*tk_DrawTextLayout) (Display *display, Drawable drawable, GC gc, Tk_TextLayout layout, int x, int y, int firstChar, int lastChar);
    void (*tk_Fill3DPolygon) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, XPoint *pointPtr, int numPoints, int borderWidth, int leftRelief);
    void (*tk_Fill3DRectangle) (Tk_Window tkwin, Drawable drawable, Tk_3DBorder border, int x, int y, int width, int height, int borderWidth, int relief);
    Tk_PhotoHandle (*tk_FindPhoto) (Tcl_Interp *interp, const char *imageName);
    Font (*tk_FontId) (Tk_Font font);
    void (*tk_Free3DBorder) (Tk_3DBorder border);
    void (*tk_FreeBitmap) (Display *display, Pixmap bitmap);
    void (*tk_FreeColor) (XColor *colorPtr);
    void (*tk_FreeColormap) (Display *display, Colormap colormap);
    void (*tk_FreeCursor) (Display *display, Tk_Cursor cursor);
    void (*tk_FreeFont) (Tk_Font f);
    void (*tk_FreeGC) (Display *display, GC gc);
    void (*tk_FreeImage) (Tk_Image image);
    void (*tk_FreeOptions) (Tk_ConfigSpec *specs, char *widgRec, Display *display, int needFlags);
    void (*tk_FreePixmap) (Display *display, Pixmap pixmap);
    void (*tk_FreeTextLayout) (Tk_TextLayout textLayout);
    void (*tk_FreeXId) (Display *display, XID xid);
    GC (*tk_GCForColor) (XColor *colorPtr, Drawable drawable);
    void (*tk_GeometryRequest) (Tk_Window tkwin, int reqWidth, int reqHeight);
    Tk_3DBorder (*tk_Get3DBorder) (Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid colorName);
    void (*tk_GetAllBindings) (Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object);
    int (*tk_GetAnchor) (Tcl_Interp *interp, const char *str, Tk_Anchor *anchorPtr);
    const char * (*tk_GetAtomName) (Tk_Window tkwin, Atom atom);
    const char * (*tk_GetBinding) (Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr);
    Pixmap (*tk_GetBitmap) (Tcl_Interp *interp, Tk_Window tkwin, const char *str);
    Pixmap (*tk_GetBitmapFromData) (Tcl_Interp *interp, Tk_Window tkwin, const char *source, int width, int height);
    int (*tk_GetCapStyle) (Tcl_Interp *interp, const char *str, int *capPtr);
    XColor * (*tk_GetColor) (Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid name);
    XColor * (*tk_GetColorByValue) (Tk_Window tkwin, XColor *colorPtr);
    Colormap (*tk_GetColormap) (Tcl_Interp *interp, Tk_Window tkwin, const char *str);
    Tk_Cursor (*tk_GetCursor) (Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid str);
    Tk_Cursor (*tk_GetCursorFromData) (Tcl_Interp *interp, Tk_Window tkwin, const char *source, const char *mask, int width, int height, int xHot, int yHot, Tk_Uid fg, Tk_Uid bg);
    Tk_Font (*tk_GetFont) (Tcl_Interp *interp, Tk_Window tkwin, const char *str);
    Tk_Font (*tk_GetFontFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    void (*tk_GetFontMetrics) (Tk_Font font, Tk_FontMetrics *fmPtr);
    GC (*tk_GetGC) (Tk_Window tkwin, unsigned long valueMask, XGCValues *valuePtr);
    Tk_Image (*tk_GetImage) (Tcl_Interp *interp, Tk_Window tkwin, const char *name, Tk_ImageChangedProc *changeProc, ClientData clientData);
    ClientData (*tk_GetImageMasterData) (Tcl_Interp *interp, const char *name, Tk_ImageType **typePtrPtr);
    Tk_ItemType * (*tk_GetItemTypes) (void);
    int (*tk_GetJoinStyle) (Tcl_Interp *interp, const char *str, int *joinPtr);
    int (*tk_GetJustify) (Tcl_Interp *interp, const char *str, Tk_Justify *justifyPtr);
    int (*tk_GetNumMainWindows) (void);
    Tk_Uid (*tk_GetOption) (Tk_Window tkwin, const char *name, const char *className);
    int (*tk_GetPixels) (Tcl_Interp *interp, Tk_Window tkwin, const char *str, int *intPtr);
    Pixmap (*tk_GetPixmap) (Display *display, Drawable d, int width, int height, int depth);
    int (*tk_GetRelief) (Tcl_Interp *interp, const char *name, int *reliefPtr);
    void (*tk_GetRootCoords) (Tk_Window tkwin, int *xPtr, int *yPtr);
    int (*tk_GetScrollInfo) (Tcl_Interp *interp, int argc, const char **argv, double *dblPtr, int *intPtr);
    int (*tk_GetScreenMM) (Tcl_Interp *interp, Tk_Window tkwin, const char *str, double *doublePtr);
    int (*tk_GetSelection) (Tcl_Interp *interp, Tk_Window tkwin, Atom selection, Atom target, Tk_GetSelProc *proc, ClientData clientData);
    Tk_Uid (*tk_GetUid) (const char *str);
    Visual * (*tk_GetVisual) (Tcl_Interp *interp, Tk_Window tkwin, const char *str, int *depthPtr, Colormap *colormapPtr);
    void (*tk_GetVRootGeometry) (Tk_Window tkwin, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr);
    int (*tk_Grab) (Tcl_Interp *interp, Tk_Window tkwin, int grabGlobal);
    void (*tk_HandleEvent) (XEvent *eventPtr);
    Tk_Window (*tk_IdToWindow) (Display *display, Window window);
    void (*tk_ImageChanged) (Tk_ImageMaster master, int x, int y, int width, int height, int imageWidth, int imageHeight);
    int (*tk_Init) (Tcl_Interp *interp);
    Atom (*tk_InternAtom) (Tk_Window tkwin, const char *name);
    int (*tk_IntersectTextLayout) (Tk_TextLayout layout, int x, int y, int width, int height);
    void (*tk_MaintainGeometry) (Tk_Window slave, Tk_Window master, int x, int y, int width, int height);
    Tk_Window (*tk_MainWindow) (Tcl_Interp *interp);
    void (*tk_MakeWindowExist) (Tk_Window tkwin);
    void (*tk_ManageGeometry) (Tk_Window tkwin, const Tk_GeomMgr *mgrPtr, ClientData clientData);
    void (*tk_MapWindow) (Tk_Window tkwin);
    int (*tk_MeasureChars) (Tk_Font tkfont, const char *source, int numBytes, int maxPixels, int flags, int *lengthPtr);
    void (*tk_MoveResizeWindow) (Tk_Window tkwin, int x, int y, int width, int height);
    void (*tk_MoveWindow) (Tk_Window tkwin, int x, int y);
    void (*tk_MoveToplevelWindow) (Tk_Window tkwin, int x, int y);
    const char * (*tk_NameOf3DBorder) (Tk_3DBorder border);
    const char * (*tk_NameOfAnchor) (Tk_Anchor anchor);
    const char * (*tk_NameOfBitmap) (Display *display, Pixmap bitmap);
    const char * (*tk_NameOfCapStyle) (int cap);
    const char * (*tk_NameOfColor) (XColor *colorPtr);
    const char * (*tk_NameOfCursor) (Display *display, Tk_Cursor cursor);
    const char * (*tk_NameOfFont) (Tk_Font font);
    const char * (*tk_NameOfImage) (Tk_ImageMaster imageMaster);
    const char * (*tk_NameOfJoinStyle) (int join);
    const char * (*tk_NameOfJustify) (Tk_Justify justify);
    const char * (*tk_NameOfRelief) (int relief);
    Tk_Window (*tk_NameToWindow) (Tcl_Interp *interp, const char *pathName, Tk_Window tkwin);
    void (*tk_OwnSelection) (Tk_Window tkwin, Atom selection, Tk_LostSelProc *proc, ClientData clientData);
    int (*tk_ParseArgv) (Tcl_Interp *interp, Tk_Window tkwin, int *argcPtr, const char **argv, Tk_ArgvInfo *argTable, int flags);
    void (*tk_PhotoPutBlock_NoComposite) (Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height);
    void (*tk_PhotoPutZoomedBlock_NoComposite) (Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height, int zoomX, int zoomY, int subsampleX, int subsampleY);
    int (*tk_PhotoGetImage) (Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr);
    void (*tk_PhotoBlank) (Tk_PhotoHandle handle);
    void (*tk_PhotoExpand_Panic) (Tk_PhotoHandle handle, int width, int height);
    void (*tk_PhotoGetSize) (Tk_PhotoHandle handle, int *widthPtr, int *heightPtr);
    void (*tk_PhotoSetSize_Panic) (Tk_PhotoHandle handle, int width, int height);
    int (*tk_PointToChar) (Tk_TextLayout layout, int x, int y);
    int (*tk_PostscriptFontName) (Tk_Font tkfont, Tcl_DString *dsPtr);
    void (*tk_PreserveColormap) (Display *display, Colormap colormap);
    void (*tk_QueueWindowEvent) (XEvent *eventPtr, Tcl_QueuePosition position);
    void (*tk_RedrawImage) (Tk_Image image, int imageX, int imageY, int width, int height, Drawable drawable, int drawableX, int drawableY);
    void (*tk_ResizeWindow) (Tk_Window tkwin, int width, int height);
    int (*tk_RestackWindow) (Tk_Window tkwin, int aboveBelow, Tk_Window other);
    Tk_RestrictProc * (*tk_RestrictEvents) (Tk_RestrictProc *proc, ClientData arg, ClientData *prevArgPtr);
    int (*tk_SafeInit) (Tcl_Interp *interp);
    const char * (*tk_SetAppName) (Tk_Window tkwin, const char *name);
    void (*tk_SetBackgroundFromBorder) (Tk_Window tkwin, Tk_3DBorder border);
    void (*tk_SetClass) (Tk_Window tkwin, const char *className);
    void (*tk_SetGrid) (Tk_Window tkwin, int reqWidth, int reqHeight, int gridWidth, int gridHeight);
    void (*tk_SetInternalBorder) (Tk_Window tkwin, int width);
    void (*tk_SetWindowBackground) (Tk_Window tkwin, unsigned long pixel);
    void (*tk_SetWindowBackgroundPixmap) (Tk_Window tkwin, Pixmap pixmap);
    void (*tk_SetWindowBorder) (Tk_Window tkwin, unsigned long pixel);
    void (*tk_SetWindowBorderWidth) (Tk_Window tkwin, int width);
    void (*tk_SetWindowBorderPixmap) (Tk_Window tkwin, Pixmap pixmap);
    void (*tk_SetWindowColormap) (Tk_Window tkwin, Colormap colormap);
    int (*tk_SetWindowVisual) (Tk_Window tkwin, Visual *visual, int depth, Colormap colormap);
    void (*tk_SizeOfBitmap) (Display *display, Pixmap bitmap, int *widthPtr, int *heightPtr);
    void (*tk_SizeOfImage) (Tk_Image image, int *widthPtr, int *heightPtr);
    int (*tk_StrictMotif) (Tk_Window tkwin);
    void (*tk_TextLayoutToPostscript) (Tcl_Interp *interp, Tk_TextLayout layout);
    int (*tk_TextWidth) (Tk_Font font, const char *str, int numBytes);
    void (*tk_UndefineCursor) (Tk_Window window);
    void (*tk_UnderlineChars) (Display *display, Drawable drawable, GC gc, Tk_Font tkfont, const char *source, int x, int y, int firstByte, int lastByte);
    void (*tk_UnderlineTextLayout) (Display *display, Drawable drawable, GC gc, Tk_TextLayout layout, int x, int y, int underline);
    void (*tk_Ungrab) (Tk_Window tkwin);
    void (*tk_UnmaintainGeometry) (Tk_Window slave, Tk_Window master);
    void (*tk_UnmapWindow) (Tk_Window tkwin);
    void (*tk_UnsetGrid) (Tk_Window tkwin);
    void (*tk_UpdatePointer) (Tk_Window tkwin, int x, int y, int state);
    Pixmap (*tk_AllocBitmapFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_3DBorder (*tk_Alloc3DBorderFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr);
    XColor * (*tk_AllocColorFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_Cursor (*tk_AllocCursorFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_Font (*tk_AllocFontFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_OptionTable (*tk_CreateOptionTable) (Tcl_Interp *interp, const Tk_OptionSpec *templatePtr);
    void (*tk_DeleteOptionTable) (Tk_OptionTable optionTable);
    void (*tk_Free3DBorderFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    void (*tk_FreeBitmapFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    void (*tk_FreeColorFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    void (*tk_FreeConfigOptions) (char *recordPtr, Tk_OptionTable optionToken, Tk_Window tkwin);
    void (*tk_FreeSavedOptions) (Tk_SavedOptions *savePtr);
    void (*tk_FreeCursorFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    void (*tk_FreeFontFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_3DBorder (*tk_Get3DBorderFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    int (*tk_GetAnchorFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tk_Anchor *anchorPtr);
    Pixmap (*tk_GetBitmapFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    XColor * (*tk_GetColorFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    Tk_Cursor (*tk_GetCursorFromObj) (Tk_Window tkwin, Tcl_Obj *objPtr);
    Tcl_Obj * (*tk_GetOptionInfo) (Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, Tcl_Obj *namePtr, Tk_Window tkwin);
    Tcl_Obj * (*tk_GetOptionValue) (Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, Tcl_Obj *namePtr, Tk_Window tkwin);
    int (*tk_GetJustifyFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, Tk_Justify *justifyPtr);
    int (*tk_GetMMFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, double *doublePtr);
    int (*tk_GetPixelsFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, int *intPtr);
    int (*tk_GetReliefFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr, int *resultPtr);
    int (*tk_GetScrollInfoObj) (Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], double *dblPtr, int *intPtr);
    int (*tk_InitOptions) (Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionToken, Tk_Window tkwin);
    void (*tk_MainEx) (int argc, char **argv, Tcl_AppInitProc *appInitProc, Tcl_Interp *interp);
    void (*tk_RestoreSavedOptions) (Tk_SavedOptions *savePtr);
    int (*tk_SetOptions) (Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, int objc, Tcl_Obj *const objv[], Tk_Window tkwin, Tk_SavedOptions *savePtr, int *maskPtr);
    void (*tk_InitConsoleChannels) (Tcl_Interp *interp);
    int (*tk_CreateConsoleWindow) (Tcl_Interp *interp);
    void (*tk_CreateSmoothMethod) (Tcl_Interp *interp, Tk_SmoothMethod *method);
    void *reserved218;
    void *reserved219;
    int (*tk_GetDash) (Tcl_Interp *interp, const char *value, Tk_Dash *dash);
    void (*tk_CreateOutline) (Tk_Outline *outline);
    void (*tk_DeleteOutline) (Display *display, Tk_Outline *outline);
    int (*tk_ConfigOutlineGC) (XGCValues *gcValues, Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline);
    int (*tk_ChangeOutlineGC) (Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline);
    int (*tk_ResetOutlineGC) (Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline);
    int (*tk_CanvasPsOutline) (Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline);
    void (*tk_SetTSOrigin) (Tk_Window tkwin, GC gc, int x, int y);
    int (*tk_CanvasGetCoordFromObj) (Tcl_Interp *interp, Tk_Canvas canvas, Tcl_Obj *obj, double *doublePtr);
    void (*tk_CanvasSetOffset) (Tk_Canvas canvas, GC gc, Tk_TSOffset *offset);
    void (*tk_DitherPhoto) (Tk_PhotoHandle handle, int x, int y, int width, int height);
    int (*tk_PostscriptBitmap) (Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psInfo, Pixmap bitmap, int startX, int startY, int width, int height);
    int (*tk_PostscriptColor) (Tcl_Interp *interp, Tk_PostscriptInfo psInfo, XColor *colorPtr);
    int (*tk_PostscriptFont) (Tcl_Interp *interp, Tk_PostscriptInfo psInfo, Tk_Font font);
    int (*tk_PostscriptImage) (Tk_Image image, Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psinfo, int x, int y, int width, int height, int prepass);
    void (*tk_PostscriptPath) (Tcl_Interp *interp, Tk_PostscriptInfo psInfo, double *coordPtr, int numPoints);
    int (*tk_PostscriptStipple) (Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psInfo, Pixmap bitmap);
    double (*tk_PostscriptY) (double y, Tk_PostscriptInfo psInfo);
    int (*tk_PostscriptPhoto) (Tcl_Interp *interp, Tk_PhotoImageBlock *blockPtr, Tk_PostscriptInfo psInfo, int width, int height);
    void (*tk_CreateClientMessageHandler) (Tk_ClientMessageProc *proc);
    void (*tk_DeleteClientMessageHandler) (Tk_ClientMessageProc *proc);
    Tk_Window (*tk_CreateAnonymousWindow) (Tcl_Interp *interp, Tk_Window parent, const char *screenName);
    void (*tk_SetClassProcs) (Tk_Window tkwin, Tk_ClassProcs *procs, ClientData instanceData);
    void (*tk_SetInternalBorderEx) (Tk_Window tkwin, int left, int right, int top, int bottom);
    void (*tk_SetMinimumRequestSize) (Tk_Window tkwin, int minWidth, int minHeight);
    void (*tk_SetCaretPos) (Tk_Window tkwin, int x, int y, int height);
    void (*tk_PhotoPutBlock_Panic) (Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height, int compRule);
    void (*tk_PhotoPutZoomedBlock_Panic) (Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height, int zoomX, int zoomY, int subsampleX, int subsampleY, int compRule);
    int (*tk_CollapseMotionEvents) (Display *display, int collapse);
    Tk_StyleEngine (*tk_RegisterStyleEngine) (const char *name, Tk_StyleEngine parent);
    Tk_StyleEngine (*tk_GetStyleEngine) (const char *name);
    int (*tk_RegisterStyledElement) (Tk_StyleEngine engine, Tk_ElementSpec *templatePtr);
    int (*tk_GetElementId) (const char *name);
    Tk_Style (*tk_CreateStyle) (const char *name, Tk_StyleEngine engine, ClientData clientData);
    Tk_Style (*tk_GetStyle) (Tcl_Interp *interp, const char *name);
    void (*tk_FreeStyle) (Tk_Style style);
    const char * (*tk_NameOfStyle) (Tk_Style style);
    Tk_Style (*tk_AllocStyleFromObj) (Tcl_Interp *interp, Tcl_Obj *objPtr);
    Tk_Style (*tk_GetStyleFromObj) (Tcl_Obj *objPtr);
    void (*tk_FreeStyleFromObj) (Tcl_Obj *objPtr);
    Tk_StyledElement (*tk_GetStyledElement) (Tk_Style style, int elementId, Tk_OptionTable optionTable);
    void (*tk_GetElementSize) (Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, int width, int height, int inner, int *widthPtr, int *heightPtr);
    void (*tk_GetElementBox) (Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, int x, int y, int width, int height, int inner, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr);
    int (*tk_GetElementBorderWidth) (Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin);
    void (*tk_DrawElement) (Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, Drawable d, int x, int y, int width, int height, int state);
    int (*tk_PhotoExpand) (Tcl_Interp *interp, Tk_PhotoHandle handle, int width, int height);
    int (*tk_PhotoPutBlock) (Tcl_Interp *interp, Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height, int compRule);
    int (*tk_PhotoPutZoomedBlock) (Tcl_Interp *interp, Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height, int zoomX, int zoomY, int subsampleX, int subsampleY, int compRule);
    int (*tk_PhotoSetSize) (Tcl_Interp *interp, Tk_PhotoHandle handle, int width, int height);
    long (*tk_GetUserInactiveTime) (Display *dpy);
    void (*tk_ResetUserInactiveTime) (Display *dpy);
    Tcl_Interp * (*tk_Interp) (Tk_Window tkwin);
    void (*tk_CreateOldImageType) (Tk_ImageType *typePtr);
    void (*tk_CreateOldPhotoImageFormat) (Tk_PhotoImageFormat *formatPtr);
} TkStubs;
extern TkStubs *tkStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
typedef struct TkRegion_ *TkRegion;
typedef int (Tk_MacOSXEmbedRegisterWinProc) (long winID, Tk_Window window);
typedef void* (Tk_MacOSXEmbedGetGrafPortProc) (Tk_Window window);
typedef int (Tk_MacOSXEmbedMakeContainerExistProc) (Tk_Window window);
typedef void (Tk_MacOSXEmbedGetClipProc) (Tk_Window window, TkRegion rgn);
typedef void (Tk_MacOSXEmbedGetOffsetInParentProc) (Tk_Window window, void *ulCorner);
#define _TKPLATDECLS 
extern void Tk_MacOSXSetEmbedHandler(
    Tk_MacOSXEmbedRegisterWinProc *registerWinProcPtr,
    Tk_MacOSXEmbedGetGrafPortProc *getPortProcPtr,
    Tk_MacOSXEmbedMakeContainerExistProc *containerExistProcPtr,
    Tk_MacOSXEmbedGetClipProc *getClipProc,
    Tk_MacOSXEmbedGetOffsetInParentProc *getOffsetProc);
extern void Tk_MacOSXTurnOffMenus(void);
extern void Tk_MacOSXTkOwnsCursor(int tkOwnsIt);
extern void TkMacOSXInitMenus(Tcl_Interp *interp);
extern void TkMacOSXInitAppleEvents(Tcl_Interp *interp);
extern void TkGenWMConfigureEvent(Tk_Window tkwin, int x, int y,
    int width, int height, int flags);
extern void TkMacOSXInvalClipRgns(Tk_Window tkwin);
extern void * TkMacOSXGetDrawablePort(Drawable drawable);
extern void * TkMacOSXGetRootControl(Drawable drawable);
extern void Tk_MacOSXSetupTkNotifier(void);
extern int Tk_MacOSXIsAppInFront(void);
typedef struct TkPlatStubs {
    int magic;
    struct TkPlatStubHooks *hooks;
    void (*tk_MacOSXSetEmbedHandler) (Tk_MacOSXEmbedRegisterWinProc *registerWinProcPtr, Tk_MacOSXEmbedGetGrafPortProc *getPortProcPtr, Tk_MacOSXEmbedMakeContainerExistProc *containerExistProcPtr, Tk_MacOSXEmbedGetClipProc *getClipProc, Tk_MacOSXEmbedGetOffsetInParentProc *getOffsetProc);
    void (*tk_MacOSXTurnOffMenus) (void);
    void (*tk_MacOSXTkOwnsCursor) (int tkOwnsIt);
    void (*tkMacOSXInitMenus) (Tcl_Interp *interp);
    void (*tkMacOSXInitAppleEvents) (Tcl_Interp *interp);
    void (*tkGenWMConfigureEvent) (Tk_Window tkwin, int x, int y, int width, int height, int flags);
    void (*tkMacOSXInvalClipRgns) (Tk_Window tkwin);
    void * (*tkMacOSXGetDrawablePort) (Drawable drawable);
    void * (*tkMacOSXGetRootControl) (Drawable drawable);
    void (*tk_MacOSXSetupTkNotifier) (void);
    int (*tk_MacOSXIsAppInFront) (void);
} TkPlatStubs;
extern TkPlatStubs *tkPlatStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define _TKINT 
#define _TKPORT 
#define _TKMACPORT 
#define XC_num_glyphs 154
#define XC_X_cursor 0
#define XC_arrow 2
#define XC_based_arrow_down 4
#define XC_based_arrow_up 6
#define XC_boat 8
#define XC_bogosity 10
#define XC_bottom_left_corner 12
#define XC_bottom_right_corner 14
#define XC_bottom_side 16
#define XC_bottom_tee 18
#define XC_box_spiral 20
#define XC_center_ptr 22
#define XC_circle 24
#define XC_clock 26
#define XC_coffee_mug 28
#define XC_cross 30
#define XC_cross_reverse 32
#define XC_crosshair 34
#define XC_diamond_cross 36
#define XC_dot 38
#define XC_dotbox 40
#define XC_double_arrow 42
#define XC_draft_large 44
#define XC_draft_small 46
#define XC_draped_box 48
#define XC_exchange 50
#define XC_fleur 52
#define XC_gobbler 54
#define XC_gumby 56
#define XC_hand1 58
#define XC_hand2 60
#define XC_heart 62
#define XC_icon 64
#define XC_iron_cross 66
#define XC_left_ptr 68
#define XC_left_side 70
#define XC_left_tee 72
#define XC_leftbutton 74
#define XC_ll_angle 76
#define XC_lr_angle 78
#define XC_man 80
#define XC_middlebutton 82
#define XC_mouse 84
#define XC_pencil 86
#define XC_pirate 88
#define XC_plus 90
#define XC_question_arrow 92
#define XC_right_ptr 94
#define XC_right_side 96
#define XC_right_tee 98
#define XC_rightbutton 100
#define XC_rtl_logo 102
#define XC_sailboat 104
#define XC_sb_down_arrow 106
#define XC_sb_h_double_arrow 108
#define XC_sb_left_arrow 110
#define XC_sb_right_arrow 112
#define XC_sb_up_arrow 114
#define XC_sb_v_double_arrow 116
#define XC_shuttle 118
#define XC_sizing 120
#define XC_spider 122
#define XC_spraycan 124
#define XC_star 126
#define XC_target 128
#define XC_tcross 130
#define XC_top_left_arrow 132
#define XC_top_left_corner 134
#define XC_top_right_corner 136
#define XC_top_side 138
#define XC_top_tee 140
#define XC_trek 142
#define XC_ul_angle 144
#define XC_umbrella 146
#define XC_ur_angle 148
#define XC_watch 150
#define XC_xterm 152
#define XK_MISCELLANY 
#define XK_LATIN1 
#define XK_LATIN2 
#define XK_LATIN3 
#define XK_LATIN4 
#define XK_GREEK 
#define XK_VoidSymbol 0xFFFFFF
#define XK_BackSpace 0xFF08
#define XK_Tab 0xFF09
#define XK_Linefeed 0xFF0A
#define XK_Clear 0xFF0B
#define XK_Return 0xFF0D
#define XK_Pause 0xFF13
#define XK_Scroll_Lock 0xFF14
#define XK_Sys_Req 0xFF15
#define XK_Escape 0xFF1B
#define XK_Delete 0xFFFF
#define XK_Multi_key 0xFF20
#define XK_Kanji 0xFF21
#define XK_Muhenkan 0xFF22
#define XK_Henkan_Mode 0xFF23
#define XK_Henkan 0xFF23
#define XK_Romaji 0xFF24
#define XK_Hiragana 0xFF25
#define XK_Katakana 0xFF26
#define XK_Hiragana_Katakana 0xFF27
#define XK_Zenkaku 0xFF28
#define XK_Hankaku 0xFF29
#define XK_Zenkaku_Hankaku 0xFF2A
#define XK_Touroku 0xFF2B
#define XK_Massyo 0xFF2C
#define XK_Kana_Lock 0xFF2D
#define XK_Kana_Shift 0xFF2E
#define XK_Eisu_Shift 0xFF2F
#define XK_Eisu_toggle 0xFF30
#define XK_Home 0xFF50
#define XK_Left 0xFF51
#define XK_Up 0xFF52
#define XK_Right 0xFF53
#define XK_Down 0xFF54
#define XK_Prior 0xFF55
#define XK_Page_Up 0xFF55
#define XK_Next 0xFF56
#define XK_Page_Down 0xFF56
#define XK_End 0xFF57
#define XK_Begin 0xFF58
#define XK_Win_L 0xFF5B
#define XK_Win_R 0xFF5C
#define XK_App 0xFF5D
#define XK_Select 0xFF60
#define XK_Print 0xFF61
#define XK_Execute 0xFF62
#define XK_Insert 0xFF63
#define XK_Undo 0xFF65
#define XK_Redo 0xFF66
#define XK_Menu 0xFF67
#define XK_Find 0xFF68
#define XK_Cancel 0xFF69
#define XK_Help 0xFF6A
#define XK_Break 0xFF6B
#define XK_Mode_switch 0xFF7E
#define XK_script_switch 0xFF7E
#define XK_Num_Lock 0xFF7F
#define XK_KP_Space 0xFF80
#define XK_KP_Tab 0xFF89
#define XK_KP_Enter 0xFF8D
#define XK_KP_F1 0xFF91
#define XK_KP_F2 0xFF92
#define XK_KP_F3 0xFF93
#define XK_KP_F4 0xFF94
#define XK_KP_Home 0xFF95
#define XK_KP_Left 0xFF96
#define XK_KP_Up 0xFF97
#define XK_KP_Right 0xFF98
#define XK_KP_Down 0xFF99
#define XK_KP_Prior 0xFF9A
#define XK_KP_Page_Up 0xFF9A
#define XK_KP_Next 0xFF9B
#define XK_KP_Page_Down 0xFF9B
#define XK_KP_End 0xFF9C
#define XK_KP_Begin 0xFF9D
#define XK_KP_Insert 0xFF9E
#define XK_KP_Delete 0xFF9F
#define XK_KP_Equal 0xFFBD
#define XK_KP_Multiply 0xFFAA
#define XK_KP_Add 0xFFAB
#define XK_KP_Separator 0xFFAC
#define XK_KP_Subtract 0xFFAD
#define XK_KP_Decimal 0xFFAE
#define XK_KP_Divide 0xFFAF
#define XK_KP_0 0xFFB0
#define XK_KP_1 0xFFB1
#define XK_KP_2 0xFFB2
#define XK_KP_3 0xFFB3
#define XK_KP_4 0xFFB4
#define XK_KP_5 0xFFB5
#define XK_KP_6 0xFFB6
#define XK_KP_7 0xFFB7
#define XK_KP_8 0xFFB8
#define XK_KP_9 0xFFB9
#define XK_F1 0xFFBE
#define XK_F2 0xFFBF
#define XK_F3 0xFFC0
#define XK_F4 0xFFC1
#define XK_F5 0xFFC2
#define XK_F6 0xFFC3
#define XK_F7 0xFFC4
#define XK_F8 0xFFC5
#define XK_F9 0xFFC6
#define XK_F10 0xFFC7
#define XK_F11 0xFFC8
#define XK_L1 0xFFC8
#define XK_F12 0xFFC9
#define XK_L2 0xFFC9
#define XK_F13 0xFFCA
#define XK_L3 0xFFCA
#define XK_F14 0xFFCB
#define XK_L4 0xFFCB
#define XK_F15 0xFFCC
#define XK_L5 0xFFCC
#define XK_F16 0xFFCD
#define XK_L6 0xFFCD
#define XK_F17 0xFFCE
#define XK_L7 0xFFCE
#define XK_F18 0xFFCF
#define XK_L8 0xFFCF
#define XK_F19 0xFFD0
#define XK_L9 0xFFD0
#define XK_F20 0xFFD1
#define XK_L10 0xFFD1
#define XK_F21 0xFFD2
#define XK_R1 0xFFD2
#define XK_F22 0xFFD3
#define XK_R2 0xFFD3
#define XK_F23 0xFFD4
#define XK_R3 0xFFD4
#define XK_F24 0xFFD5
#define XK_R4 0xFFD5
#define XK_F25 0xFFD6
#define XK_R5 0xFFD6
#define XK_F26 0xFFD7
#define XK_R6 0xFFD7
#define XK_F27 0xFFD8
#define XK_R7 0xFFD8
#define XK_F28 0xFFD9
#define XK_R8 0xFFD9
#define XK_F29 0xFFDA
#define XK_R9 0xFFDA
#define XK_F30 0xFFDB
#define XK_R10 0xFFDB
#define XK_F31 0xFFDC
#define XK_R11 0xFFDC
#define XK_F32 0xFFDD
#define XK_R12 0xFFDD
#define XK_F33 0xFFDE
#define XK_R13 0xFFDE
#define XK_F34 0xFFDF
#define XK_R14 0xFFDF
#define XK_F35 0xFFE0
#define XK_R15 0xFFE0
#define XK_Shift_L 0xFFE1
#define XK_Shift_R 0xFFE2
#define XK_Control_L 0xFFE3
#define XK_Control_R 0xFFE4
#define XK_Caps_Lock 0xFFE5
#define XK_Shift_Lock 0xFFE6
#define XK_Meta_L 0xFFE7
#define XK_Meta_R 0xFFE8
#define XK_Alt_L 0xFFE9
#define XK_Alt_R 0xFFEA
#define XK_Super_L 0xFFEB
#define XK_Super_R 0xFFEC
#define XK_Hyper_L 0xFFED
#define XK_Hyper_R 0xFFEE
#define XK_space 0x020
#define XK_exclam 0x021
#define XK_quotedbl 0x022
#define XK_numbersign 0x023
#define XK_dollar 0x024
#define XK_percent 0x025
#define XK_ampersand 0x026
#define XK_apostrophe 0x027
#define XK_quoteright 0x027
#define XK_parenleft 0x028
#define XK_parenright 0x029
#define XK_asterisk 0x02a
#define XK_plus 0x02b
#define XK_comma 0x02c
#define XK_minus 0x02d
#define XK_period 0x02e
#define XK_slash 0x02f
#define XK_0 0x030
#define XK_1 0x031
#define XK_2 0x032
#define XK_3 0x033
#define XK_4 0x034
#define XK_5 0x035
#define XK_6 0x036
#define XK_7 0x037
#define XK_8 0x038
#define XK_9 0x039
#define XK_colon 0x03a
#define XK_semicolon 0x03b
#define XK_less 0x03c
#define XK_equal 0x03d
#define XK_greater 0x03e
#define XK_question 0x03f
#define XK_at 0x040
#define XK_A 0x041
#define XK_B 0x042
#define XK_C 0x043
#define XK_D 0x044
#define XK_E 0x045
#define XK_F 0x046
#define XK_G 0x047
#define XK_H 0x048
#define XK_I 0x049
#define XK_J 0x04a
#define XK_K 0x04b
#define XK_L 0x04c
#define XK_M 0x04d
#define XK_N 0x04e
#define XK_O 0x04f
#define XK_P 0x050
#define XK_Q 0x051
#define XK_R 0x052
#define XK_S 0x053
#define XK_T 0x054
#define XK_U 0x055
#define XK_V 0x056
#define XK_W 0x057
#define XK_X 0x058
#define XK_Y 0x059
#define XK_Z 0x05a
#define XK_bracketleft 0x05b
#define XK_backslash 0x05c
#define XK_bracketright 0x05d
#define XK_asciicircum 0x05e
#define XK_underscore 0x05f
#define XK_grave 0x060
#define XK_quoteleft 0x060
#define XK_a 0x061
#define XK_b 0x062
#define XK_c 0x063
#define XK_d 0x064
#define XK_e 0x065
#define XK_f 0x066
#define XK_g 0x067
#define XK_h 0x068
#define XK_i 0x069
#define XK_j 0x06a
#define XK_k 0x06b
#define XK_l 0x06c
#define XK_m 0x06d
#define XK_n 0x06e
#define XK_o 0x06f
#define XK_p 0x070
#define XK_q 0x071
#define XK_r 0x072
#define XK_s 0x073
#define XK_t 0x074
#define XK_u 0x075
#define XK_v 0x076
#define XK_w 0x077
#define XK_x 0x078
#define XK_y 0x079
#define XK_z 0x07a
#define XK_braceleft 0x07b
#define XK_bar 0x07c
#define XK_braceright 0x07d
#define XK_asciitilde 0x07e
#define XK_nobreakspace 0x0a0
#define XK_exclamdown 0x0a1
#define XK_cent 0x0a2
#define XK_sterling 0x0a3
#define XK_currency 0x0a4
#define XK_yen 0x0a5
#define XK_brokenbar 0x0a6
#define XK_section 0x0a7
#define XK_diaeresis 0x0a8
#define XK_copyright 0x0a9
#define XK_ordfeminine 0x0aa
#define XK_guillemotleft 0x0ab
#define XK_notsign 0x0ac
#define XK_hyphen 0x0ad
#define XK_registered 0x0ae
#define XK_macron 0x0af
#define XK_degree 0x0b0
#define XK_plusminus 0x0b1
#define XK_twosuperior 0x0b2
#define XK_threesuperior 0x0b3
#define XK_acute 0x0b4
#define XK_mu 0x0b5
#define XK_paragraph 0x0b6
#define XK_periodcentered 0x0b7
#define XK_cedilla 0x0b8
#define XK_onesuperior 0x0b9
#define XK_masculine 0x0ba
#define XK_guillemotright 0x0bb
#define XK_onequarter 0x0bc
#define XK_onehalf 0x0bd
#define XK_threequarters 0x0be
#define XK_questiondown 0x0bf
#define XK_Agrave 0x0c0
#define XK_Aacute 0x0c1
#define XK_Acircumflex 0x0c2
#define XK_Atilde 0x0c3
#define XK_Adiaeresis 0x0c4
#define XK_Aring 0x0c5
#define XK_AE 0x0c6
#define XK_Ccedilla 0x0c7
#define XK_Egrave 0x0c8
#define XK_Eacute 0x0c9
#define XK_Ecircumflex 0x0ca
#define XK_Ediaeresis 0x0cb
#define XK_Igrave 0x0cc
#define XK_Iacute 0x0cd
#define XK_Icircumflex 0x0ce
#define XK_Idiaeresis 0x0cf
#define XK_ETH 0x0d0
#define XK_Eth 0x0d0
#define XK_Ntilde 0x0d1
#define XK_Ograve 0x0d2
#define XK_Oacute 0x0d3
#define XK_Ocircumflex 0x0d4
#define XK_Otilde 0x0d5
#define XK_Odiaeresis 0x0d6
#define XK_multiply 0x0d7
#define XK_Ooblique 0x0d8
#define XK_Ugrave 0x0d9
#define XK_Uacute 0x0da
#define XK_Ucircumflex 0x0db
#define XK_Udiaeresis 0x0dc
#define XK_Yacute 0x0dd
#define XK_THORN 0x0de
#define XK_Thorn 0x0de
#define XK_ssharp 0x0df
#define XK_agrave 0x0e0
#define XK_aacute 0x0e1
#define XK_acircumflex 0x0e2
#define XK_atilde 0x0e3
#define XK_adiaeresis 0x0e4
#define XK_aring 0x0e5
#define XK_ae 0x0e6
#define XK_ccedilla 0x0e7
#define XK_egrave 0x0e8
#define XK_eacute 0x0e9
#define XK_ecircumflex 0x0ea
#define XK_ediaeresis 0x0eb
#define XK_igrave 0x0ec
#define XK_iacute 0x0ed
#define XK_icircumflex 0x0ee
#define XK_idiaeresis 0x0ef
#define XK_eth 0x0f0
#define XK_ntilde 0x0f1
#define XK_ograve 0x0f2
#define XK_oacute 0x0f3
#define XK_ocircumflex 0x0f4
#define XK_otilde 0x0f5
#define XK_odiaeresis 0x0f6
#define XK_division 0x0f7
#define XK_oslash 0x0f8
#define XK_ugrave 0x0f9
#define XK_uacute 0x0fa
#define XK_ucircumflex 0x0fb
#define XK_udiaeresis 0x0fc
#define XK_yacute 0x0fd
#define XK_thorn 0x0fe
#define XK_ydiaeresis 0x0ff
#define XK_Aogonek 0x1a1
#define XK_breve 0x1a2
#define XK_Lstroke 0x1a3
#define XK_Lcaron 0x1a5
#define XK_Sacute 0x1a6
#define XK_Scaron 0x1a9
#define XK_Scedilla 0x1aa
#define XK_Tcaron 0x1ab
#define XK_Zacute 0x1ac
#define XK_Zcaron 0x1ae
#define XK_Zabovedot 0x1af
#define XK_aogonek 0x1b1
#define XK_ogonek 0x1b2
#define XK_lstroke 0x1b3
#define XK_lcaron 0x1b5
#define XK_sacute 0x1b6
#define XK_caron 0x1b7
#define XK_scaron 0x1b9
#define XK_scedilla 0x1ba
#define XK_tcaron 0x1bb
#define XK_zacute 0x1bc
#define XK_doubleacute 0x1bd
#define XK_zcaron 0x1be
#define XK_zabovedot 0x1bf
#define XK_Racute 0x1c0
#define XK_Abreve 0x1c3
#define XK_Lacute 0x1c5
#define XK_Cacute 0x1c6
#define XK_Ccaron 0x1c8
#define XK_Eogonek 0x1ca
#define XK_Ecaron 0x1cc
#define XK_Dcaron 0x1cf
#define XK_Dstroke 0x1d0
#define XK_Nacute 0x1d1
#define XK_Ncaron 0x1d2
#define XK_Odoubleacute 0x1d5
#define XK_Rcaron 0x1d8
#define XK_Uring 0x1d9
#define XK_Udoubleacute 0x1db
#define XK_Tcedilla 0x1de
#define XK_racute 0x1e0
#define XK_abreve 0x1e3
#define XK_lacute 0x1e5
#define XK_cacute 0x1e6
#define XK_ccaron 0x1e8
#define XK_eogonek 0x1ea
#define XK_ecaron 0x1ec
#define XK_dcaron 0x1ef
#define XK_dstroke 0x1f0
#define XK_nacute 0x1f1
#define XK_ncaron 0x1f2
#define XK_odoubleacute 0x1f5
#define XK_udoubleacute 0x1fb
#define XK_rcaron 0x1f8
#define XK_uring 0x1f9
#define XK_tcedilla 0x1fe
#define XK_abovedot 0x1ff
#define XK_Hstroke 0x2a1
#define XK_Hcircumflex 0x2a6
#define XK_Iabovedot 0x2a9
#define XK_Gbreve 0x2ab
#define XK_Jcircumflex 0x2ac
#define XK_hstroke 0x2b1
#define XK_hcircumflex 0x2b6
#define XK_idotless 0x2b9
#define XK_gbreve 0x2bb
#define XK_jcircumflex 0x2bc
#define XK_Cabovedot 0x2c5
#define XK_Ccircumflex 0x2c6
#define XK_Gabovedot 0x2d5
#define XK_Gcircumflex 0x2d8
#define XK_Ubreve 0x2dd
#define XK_Scircumflex 0x2de
#define XK_cabovedot 0x2e5
#define XK_ccircumflex 0x2e6
#define XK_gabovedot 0x2f5
#define XK_gcircumflex 0x2f8
#define XK_ubreve 0x2fd
#define XK_scircumflex 0x2fe
#define XK_kra 0x3a2
#define XK_kappa 0x3a2
#define XK_Rcedilla 0x3a3
#define XK_Itilde 0x3a5
#define XK_Lcedilla 0x3a6
#define XK_Emacron 0x3aa
#define XK_Gcedilla 0x3ab
#define XK_Tslash 0x3ac
#define XK_rcedilla 0x3b3
#define XK_itilde 0x3b5
#define XK_lcedilla 0x3b6
#define XK_emacron 0x3ba
#define XK_gcedilla 0x3bb
#define XK_tslash 0x3bc
#define XK_ENG 0x3bd
#define XK_eng 0x3bf
#define XK_Amacron 0x3c0
#define XK_Iogonek 0x3c7
#define XK_Eabovedot 0x3cc
#define XK_Imacron 0x3cf
#define XK_Ncedilla 0x3d1
#define XK_Omacron 0x3d2
#define XK_Kcedilla 0x3d3
#define XK_Uogonek 0x3d9
#define XK_Utilde 0x3dd
#define XK_Umacron 0x3de
#define XK_amacron 0x3e0
#define XK_iogonek 0x3e7
#define XK_eabovedot 0x3ec
#define XK_imacron 0x3ef
#define XK_ncedilla 0x3f1
#define XK_omacron 0x3f2
#define XK_kcedilla 0x3f3
#define XK_uogonek 0x3f9
#define XK_utilde 0x3fd
#define XK_umacron 0x3fe
#define XK_Greek_ALPHAaccent 0x7a1
#define XK_Greek_EPSILONaccent 0x7a2
#define XK_Greek_ETAaccent 0x7a3
#define XK_Greek_IOTAaccent 0x7a4
#define XK_Greek_IOTAdiaeresis 0x7a5
#define XK_Greek_OMICRONaccent 0x7a7
#define XK_Greek_UPSILONaccent 0x7a8
#define XK_Greek_UPSILONdieresis 0x7a9
#define XK_Greek_OMEGAaccent 0x7ab
#define XK_Greek_accentdieresis 0x7ae
#define XK_Greek_horizbar 0x7af
#define XK_Greek_alphaaccent 0x7b1
#define XK_Greek_epsilonaccent 0x7b2
#define XK_Greek_etaaccent 0x7b3
#define XK_Greek_iotaaccent 0x7b4
#define XK_Greek_iotadieresis 0x7b5
#define XK_Greek_iotaaccentdieresis 0x7b6
#define XK_Greek_omicronaccent 0x7b7
#define XK_Greek_upsilonaccent 0x7b8
#define XK_Greek_upsilondieresis 0x7b9
#define XK_Greek_upsilonaccentdieresis 0x7ba
#define XK_Greek_omegaaccent 0x7bb
#define XK_Greek_ALPHA 0x7c1
#define XK_Greek_BETA 0x7c2
#define XK_Greek_GAMMA 0x7c3
#define XK_Greek_DELTA 0x7c4
#define XK_Greek_EPSILON 0x7c5
#define XK_Greek_ZETA 0x7c6
#define XK_Greek_ETA 0x7c7
#define XK_Greek_THETA 0x7c8
#define XK_Greek_IOTA 0x7c9
#define XK_Greek_KAPPA 0x7ca
#define XK_Greek_LAMDA 0x7cb
#define XK_Greek_LAMBDA 0x7cb
#define XK_Greek_MU 0x7cc
#define XK_Greek_NU 0x7cd
#define XK_Greek_XI 0x7ce
#define XK_Greek_OMICRON 0x7cf
#define XK_Greek_PI 0x7d0
#define XK_Greek_RHO 0x7d1
#define XK_Greek_SIGMA 0x7d2
#define XK_Greek_TAU 0x7d4
#define XK_Greek_UPSILON 0x7d5
#define XK_Greek_PHI 0x7d6
#define XK_Greek_CHI 0x7d7
#define XK_Greek_PSI 0x7d8
#define XK_Greek_OMEGA 0x7d9
#define XK_Greek_alpha 0x7e1
#define XK_Greek_beta 0x7e2
#define XK_Greek_gamma 0x7e3
#define XK_Greek_delta 0x7e4
#define XK_Greek_epsilon 0x7e5
#define XK_Greek_zeta 0x7e6
#define XK_Greek_eta 0x7e7
#define XK_Greek_theta 0x7e8
#define XK_Greek_iota 0x7e9
#define XK_Greek_kappa 0x7ea
#define XK_Greek_lamda 0x7eb
#define XK_Greek_lambda 0x7eb
#define XK_Greek_mu 0x7ec
#define XK_Greek_nu 0x7ed
#define XK_Greek_xi 0x7ee
#define XK_Greek_omicron 0x7ef
#define XK_Greek_pi 0x7f0
#define XK_Greek_rho 0x7f1
#define XK_Greek_sigma 0x7f2
#define XK_Greek_finalsmallsigma 0x7f3
#define XK_Greek_tau 0x7f4
#define XK_Greek_upsilon 0x7f5
#define XK_Greek_phi 0x7f6
#define XK_Greek_chi 0x7f7
#define XK_Greek_psi 0x7f8
#define XK_Greek_omega 0x7f9
#define XK_Greek_switch 0xFF7E
#define XATOM_H 1
#define XA_PRIMARY ((Atom) 1)
#define XA_SECONDARY ((Atom) 2)
#define XA_ARC ((Atom) 3)
#define XA_ATOM ((Atom) 4)
#define XA_BITMAP ((Atom) 5)
#define XA_CARDINAL ((Atom) 6)
#define XA_COLORMAP ((Atom) 7)
#define XA_CURSOR ((Atom) 8)
#define XA_CUT_BUFFER0 ((Atom) 9)
#define XA_CUT_BUFFER1 ((Atom) 10)
#define XA_CUT_BUFFER2 ((Atom) 11)
#define XA_CUT_BUFFER3 ((Atom) 12)
#define XA_CUT_BUFFER4 ((Atom) 13)
#define XA_CUT_BUFFER5 ((Atom) 14)
#define XA_CUT_BUFFER6 ((Atom) 15)
#define XA_CUT_BUFFER7 ((Atom) 16)
#define XA_DRAWABLE ((Atom) 17)
#define XA_FONT ((Atom) 18)
#define XA_INTEGER ((Atom) 19)
#define XA_PIXMAP ((Atom) 20)
#define XA_POINT ((Atom) 21)
#define XA_RECTANGLE ((Atom) 22)
#define XA_RESOURCE_MANAGER ((Atom) 23)
#define XA_RGB_COLOR_MAP ((Atom) 24)
#define XA_RGB_BEST_MAP ((Atom) 25)
#define XA_RGB_BLUE_MAP ((Atom) 26)
#define XA_RGB_DEFAULT_MAP ((Atom) 27)
#define XA_RGB_GRAY_MAP ((Atom) 28)
#define XA_RGB_GREEN_MAP ((Atom) 29)
#define XA_RGB_RED_MAP ((Atom) 30)
#define XA_STRING ((Atom) 31)
#define XA_VISUALID ((Atom) 32)
#define XA_WINDOW ((Atom) 33)
#define XA_WM_COMMAND ((Atom) 34)
#define XA_WM_HINTS ((Atom) 35)
#define XA_WM_CLIENT_MACHINE ((Atom) 36)
#define XA_WM_ICON_NAME ((Atom) 37)
#define XA_WM_ICON_SIZE ((Atom) 38)
#define XA_WM_NAME ((Atom) 39)
#define XA_WM_NORMAL_HINTS ((Atom) 40)
#define XA_WM_SIZE_HINTS ((Atom) 41)
#define XA_WM_ZOOM_HINTS ((Atom) 42)
#define XA_MIN_SPACE ((Atom) 43)
#define XA_NORM_SPACE ((Atom) 44)
#define XA_MAX_SPACE ((Atom) 45)
#define XA_END_SPACE ((Atom) 46)
#define XA_SUPERSCRIPT_X ((Atom) 47)
#define XA_SUPERSCRIPT_Y ((Atom) 48)
#define XA_SUBSCRIPT_X ((Atom) 49)
#define XA_SUBSCRIPT_Y ((Atom) 50)
#define XA_UNDERLINE_POSITION ((Atom) 51)
#define XA_UNDERLINE_THICKNESS ((Atom) 52)
#define XA_STRIKEOUT_ASCENT ((Atom) 53)
#define XA_STRIKEOUT_DESCENT ((Atom) 54)
#define XA_ITALIC_ANGLE ((Atom) 55)
#define XA_X_HEIGHT ((Atom) 56)
#define XA_QUAD_WIDTH ((Atom) 57)
#define XA_WEIGHT ((Atom) 58)
#define XA_POINT_SIZE ((Atom) 59)
#define XA_RESOLUTION ((Atom) 60)
#define XA_COPYRIGHT ((Atom) 61)
#define XA_NOTICE ((Atom) 62)
#define XA_FONT_NAME ((Atom) 63)
#define XA_FAMILY_NAME ((Atom) 64)
#define XA_FULL_NAME ((Atom) 65)
#define XA_CAP_HEIGHT ((Atom) 66)
#define XA_WM_CLASS ((Atom) 67)
#define XA_WM_TRANSIENT_FOR ((Atom) 68)
#define XA_LAST_PREDEFINED ((Atom) 68)
#define SELECT_MASK fd_set
#define FD_SETSIZE 256
#define howmany(x,y) (((x)+((y)-1))/(y))
#define NFDBITS NBBY*sizeof(fd_mask)
#define MASK_SIZE howmany(FD_SETSIZE, NFDBITS)
#define NBBY 8
#define REDO_KEYSYM_LOOKUP 
#define XFlush(display) 
#define XFree(data) {if ((data) != NULL) ckfree((char *) (data));}
#define XGrabServer(display) 
#define XNoOp(display) {display->request++;}
#define XUngrabServer(display) 
#define XSynchronize(display,bool) {display->request++;}
#define XVisualIDFromVisual(visual) (visual->visualid)
#define TkFreeWindowId(dispPtr,w) 
#define TkInitXId(dispPtr) 
#define TkpCmapStressed(tkwin,colormap) (0)
#define TkpFreeColor(tkColPtr) 
#define TkSetPixmapColormap(p,c) {}
#define TkpSync(display) 
#define PIXEL_MAGIC ((unsigned char) 0x69)
#define TkpGetPixel(p) ((((((PIXEL_MAGIC << 8) | (((p)->red >> 8) & 0xff)) << 8) | (((p)->green >> 8) & 0xff)) << 8) | (((p)->blue >> 8) & 0xff))
#define TkpPrintWindowId(buf,w) sprintf((buf), "0x%x", (unsigned int) (w))
#define TkpScanWindowId(i,s,wp) Tcl_GetInt((i),(s),(int *) (wp))
#define TK_NO_DOUBLE_BUFFERING 1
#define TRANSPARENT_PIXEL 30
#define HIGHLIGHT_PIXEL 31
#define HIGHLIGHT_SECONDARY_PIXEL 32
#define HIGHLIGHT_TEXT_PIXEL 33
#define HIGHLIGHT_ALTERNATE_PIXEL 34
#define CONTROL_TEXT_PIXEL 35
#define CONTROL_BODY_PIXEL 37
#define CONTROL_FRAME_PIXEL 39
#define WINDOW_BODY_PIXEL 41
#define MENU_ACTIVE_PIXEL 43
#define MENU_ACTIVE_TEXT_PIXEL 45
#define MENU_BACKGROUND_PIXEL 47
#define MENU_DISABLED_PIXEL 49
#define MENU_TEXT_PIXEL 51
#define APPEARANCE_PIXEL 52
#undef MODULE_SCOPE
#define MODULE_SCOPE extern
#define INT2PTR(p) ((void*)(p))
#define PTR2INT(p) ((int)(p))
#define UINT2PTR(p) ((void*)(p))
#define PTR2UINT(p) ((unsigned int)(p))
typedef struct TkColormap TkColormap;
typedef struct TkFontAttributes TkFontAttributes;
typedef struct TkGrabEvent TkGrabEvent;
typedef struct TkpCursor_ *TkpCursor;
typedef struct TkRegion_ *TkRegion;
typedef struct TkStressedCmap TkStressedCmap;
typedef struct TkBindInfo_ *TkBindInfo;
typedef int (TkBindEvalProc)(ClientData clientData, Tcl_Interp *interp,
 XEvent *eventPtr, Tk_Window tkwin, KeySym keySym);
typedef void (TkBindFreeProc)(ClientData clientData);
typedef struct TkCursor {
    Tk_Cursor cursor;
    Display *display;
    int resourceRefCount;
    int objRefCount;
    Tcl_HashTable *otherTable;
    Tcl_HashEntry *hashPtr;
    Tcl_HashEntry *idHashPtr;
    struct TkCursor *nextPtr;
} TkCursor;
typedef struct TkCaret {
    struct TkWindow *winPtr;
    int x;
    int y;
    int height;
} TkCaret;
typedef struct TkDisplay {
    Display *display;
    struct TkDisplay *nextPtr;
    char *name;
    Time lastEventTime;
    int borderInit;
    Tcl_HashTable borderTable;
    int atomInit;
    Tcl_HashTable nameTable;
    Tcl_HashTable atomTable;
    int bindInfoStale;
    unsigned int modeModMask;
    unsigned int metaModMask;
    unsigned int altModMask;
    enum {LU_IGNORE, LU_CAPS, LU_SHIFT} lockUsage;
    int numModKeyCodes;
    KeyCode *modKeyCodes;
    int bitmapInit;
    int bitmapAutoNumber;
    Tcl_HashTable bitmapNameTable;
    Tcl_HashTable bitmapIdTable;
    Tcl_HashTable bitmapDataTable;
    int numIdSearches;
    int numSlowSearches;
    int colorInit;
    TkStressedCmap *stressPtr;
    Tcl_HashTable colorNameTable;
    Tcl_HashTable colorValueTable;
    int cursorInit;
    Tcl_HashTable cursorNameTable;
    Tcl_HashTable cursorDataTable;
    Tcl_HashTable cursorIdTable;
    char cursorString[20];
    Font cursorFont;
    struct TkErrorHandler *errorPtr;
    int deleteCount;
    struct TkWindowEvent *delayedMotionPtr;
    int focusDebug;
    struct TkWindow *implicitWinPtr;
    struct TkWindow *focusPtr;
    Tcl_HashTable gcValueTable;
    Tcl_HashTable gcIdTable;
    int gcInit;
    Tcl_HashTable maintainHashTable;
    int geomInit;
    Tcl_HashTable uidTable;
    int uidInit;
    struct TkWindow *grabWinPtr;
    struct TkWindow *eventualGrabWinPtr;
    struct TkWindow *buttonWinPtr;
    struct TkWindow *serverWinPtr;
    TkGrabEvent *firstGrabEventPtr;
    TkGrabEvent *lastGrabEventPtr;
    int grabFlags;
    int gridInit;
    Tcl_HashTable gridHashTable;
    int imageId;
    int postCommandGeneration;
    int packInit;
    Tcl_HashTable packerHashTable;
    int placeInit;
    Tcl_HashTable masterTable;
    Tcl_HashTable slaveTable;
    struct TkSelectionInfo *selectionInfoPtr;
    Atom multipleAtom;
    Atom incrAtom;
    Atom targetsAtom;
    Atom timestampAtom;
    Atom textAtom;
    Atom compoundTextAtom;
    Atom applicationAtom;
    Atom windowAtom;
    Atom clipboardAtom;
    Atom utf8Atom;
    Tk_Window clipWindow;
    int clipboardActive;
    struct TkMainInfo *clipboardAppPtr;
    struct TkClipboardTarget *clipTargetPtr;
    Tk_Window commTkwin;
    Atom commProperty;
    Atom registryProperty;
    Atom appNameProperty;
    struct TkIdStack *idStackPtr;
    XID (*defaultAllocProc) (Display *display);
    struct TkIdStack *windowStackPtr;
    Tcl_TimerToken idCleanupScheduled;
    struct TkWmInfo *firstWmPtr;
    struct TkWmInfo *foregroundWmPtr;
    int destroyCount;
    unsigned long lastDestroyRequest;
    TkColormap *cmapPtr;
    Tcl_HashTable winTable;
    int refCount;
    int mouseButtonState;
    Window mouseButtonWindow;
    Window warpWindow;
    int warpX;
    int warpY;
    unsigned int flags;
    TkCaret caret;
    int iconDataSize;
    unsigned char *iconDataPtr;
} TkDisplay;
#define TK_DISPLAY_COLLAPSE_MOTION_EVENTS (1 << 0)
#define TK_DISPLAY_USE_IM (1 << 1)
#define TK_DISPLAY_WM_TRACING (1 << 3)
#define TK_DISPLAY_IN_WARP (1 << 4)
typedef struct TkErrorHandler {
    TkDisplay *dispPtr;
    unsigned long firstRequest;
    unsigned long lastRequest;
    int error;
    int request;
    int minorCode;
    Tk_ErrorProc *errorProc;
    ClientData clientData;
    struct TkErrorHandler *nextPtr;
} TkErrorHandler;
typedef struct TkEventHandler {
    unsigned long mask;
    Tk_EventProc *proc;
    ClientData clientData;
    struct TkEventHandler *nextPtr;
} TkEventHandler;
typedef struct TkMainInfo {
    int refCount;
    struct TkWindow *winPtr;
    Tcl_Interp *interp;
    Tcl_HashTable nameTable;
    long deletionEpoch;
    Tk_BindingTable bindingTable;
    TkBindInfo bindInfo;
    struct TkFontInfo *fontInfoPtr;
    struct TkToplevelFocusInfo *tlFocusPtr;
    struct TkDisplayFocusInfo *displayFocusPtr;
    struct ElArray *optionRootPtr;
    Tcl_HashTable imageTable;
    int strictMotif;
    int alwaysShowSelection;
    struct TkMainInfo *nextPtr;
} TkMainInfo;
typedef struct {
    const char *source;
    int width, height;
    int native;
} TkPredefBitmap;
typedef struct TkWindow {
    Display *display;
    TkDisplay *dispPtr;
    int screenNum;
    Visual *visual;
    int depth;
    Window window;
    struct TkWindow *childList;
    struct TkWindow *lastChildPtr;
    struct TkWindow *parentPtr;
    struct TkWindow *nextPtr;
    TkMainInfo *mainPtr;
    char *pathName;
    Tk_Uid nameUid;
    Tk_Uid classUid;
    XWindowChanges changes;
    unsigned int dirtyChanges;
    XSetWindowAttributes atts;
    unsigned long dirtyAtts;
    unsigned int flags;
    TkEventHandler *handlerList;
    ClientData *tagPtr;
    int numTags;
    int optionLevel;
    struct TkSelHandler *selHandlerList;
    const Tk_GeomMgr *geomMgrPtr;
    ClientData geomData;
    int reqWidth, reqHeight;
    int internalBorderLeft;
    struct TkWmInfo *wmInfoPtr;
    Tk_ClassProcs *classProcsPtr;
    ClientData instanceData;
    struct TkWindowPrivate *privatePtr;
    int internalBorderRight;
    int internalBorderTop;
    int internalBorderBottom;
    int minReqWidth;
    int minReqHeight;
} TkWindow;
typedef struct {
    XKeyEvent keyEvent;
    char *charValuePtr;
    int charValueLen;
} TkKeyEvent;
typedef struct TkStateMap {
    int numKey;
    const char *strKey;
} TkStateMap;
typedef struct TkpClipMask {
    int type;
    union {
 Pixmap pixmap;
 TkRegion region;
    } value;
} TkpClipMask;
#define TKP_CLIP_PIXMAP 0
#define TKP_CLIP_REGION 1
extern TkDisplay *tkDisplayList;
#define TK_GRAB_NONE 0
#define TK_GRAB_IN_TREE 1
#define TK_GRAB_ANCESTOR 2
#define TK_GRAB_EXCLUDED 3
#define TK_ISOLATE_END 32
#define UCHAR(c) ((unsigned char) (c))
#define EMBEDDED_APP_WANTS_FOCUS (NotifyNormal + 20)
#define META_MASK (AnyModifier<<1)
#define ALT_MASK (AnyModifier<<2)
#define EXTENDED_MASK (AnyModifier<<3)
extern Tcl_ObjType tkBorderObjType;
extern Tcl_ObjType tkBitmapObjType;
extern Tcl_ObjType tkColorObjType;
extern Tcl_ObjType tkCursorObjType;
extern Tcl_ObjType tkFontObjType;
extern Tcl_ObjType tkOptionObjType;
extern Tcl_ObjType tkStateKeyObjType;
extern Tcl_ObjType tkTextIndexType;
extern Tk_SmoothMethod tkBezierSmoothMethod;
extern Tk_ImageType tkBitmapImageType;
extern Tk_PhotoImageFormat tkImgFmtGIF;
extern void (*tkHandleEventProc) (XEvent* eventPtr);
extern Tk_PhotoImageFormat tkImgFmtPPM;
extern TkMainInfo *tkMainWindowList;
extern Tk_ImageType tkPhotoImageType;
extern Tcl_HashTable tkPredefBitmapTable;
#define _TKINTDECLS 
extern TkWindow * TkAllocWindow(TkDisplay *dispPtr, int screenNum,
    TkWindow *parentPtr);
extern void TkBezierPoints(double control[], int numSteps,
    double *coordPtr);
extern void TkBezierScreenPoints(Tk_Canvas canvas,
    double control[], int numSteps,
    XPoint *xPointPtr);
extern void TkBindDeadWindow(TkWindow *winPtr);
extern void TkBindEventProc(TkWindow *winPtr, XEvent *eventPtr);
extern void TkBindFree(TkMainInfo *mainPtr);
extern void TkBindInit(TkMainInfo *mainPtr);
extern void TkChangeEventWindow(XEvent *eventPtr,
    TkWindow *winPtr);
extern int TkClipInit(Tcl_Interp *interp, TkDisplay *dispPtr);
extern void TkComputeAnchor(Tk_Anchor anchor, Tk_Window tkwin,
    int padX, int padY, int innerWidth,
    int innerHeight, int *xPtr, int *yPtr);
extern int TkCopyAndGlobalEval(Tcl_Interp *interp, char *script);
extern unsigned long TkCreateBindingProcedure(Tcl_Interp *interp,
    Tk_BindingTable bindingTable,
    ClientData object, const char *eventString,
    TkBindEvalProc *evalProc,
    TkBindFreeProc *freeProc,
    ClientData clientData);
extern TkCursor * TkCreateCursorFromData(Tk_Window tkwin,
    const char *source, const char *mask,
    int width, int height, int xHot, int yHot,
    XColor fg, XColor bg);
extern int TkCreateFrame(ClientData clientData,
    Tcl_Interp *interp, int argc, char **argv,
    int toplevel, char *appName);
extern Tk_Window TkCreateMainWindow(Tcl_Interp *interp,
    const char *screenName, char *baseName);
extern Time TkCurrentTime(TkDisplay *dispPtr);
extern void TkDeleteAllImages(TkMainInfo *mainPtr);
extern void TkDoConfigureNotify(TkWindow *winPtr);
extern void TkDrawInsetFocusHighlight(Tk_Window tkwin, GC gc,
    int width, Drawable drawable, int padding);
extern void TkEventDeadWindow(TkWindow *winPtr);
extern void TkFillPolygon(Tk_Canvas canvas, double *coordPtr,
    int numPoints, Display *display,
    Drawable drawable, GC gc, GC outlineGC);
extern int TkFindStateNum(Tcl_Interp *interp,
    const char *option, const TkStateMap *mapPtr,
    const char *strKey);
extern char * TkFindStateString(const TkStateMap *mapPtr,
    int numKey);
extern void TkFocusDeadWindow(TkWindow *winPtr);
extern int TkFocusFilterEvent(TkWindow *winPtr,
    XEvent *eventPtr);
extern TkWindow * TkFocusKeyEvent(TkWindow *winPtr, XEvent *eventPtr);
extern void TkFontPkgInit(TkMainInfo *mainPtr);
extern void TkFontPkgFree(TkMainInfo *mainPtr);
extern void TkFreeBindingTags(TkWindow *winPtr);
extern void TkpFreeCursor(TkCursor *cursorPtr);
extern char * TkGetBitmapData(Tcl_Interp *interp, char *string,
    char *fileName, int *widthPtr,
    int *heightPtr, int *hotXPtr, int *hotYPtr);
extern void TkGetButtPoints(double p1[], double p2[],
    double width, int project, double m1[],
    double m2[]);
extern TkCursor * TkGetCursorByName(Tcl_Interp *interp,
    Tk_Window tkwin, Tk_Uid string);
extern const char * TkGetDefaultScreenName(Tcl_Interp *interp,
    const char *screenName);
extern TkDisplay * TkGetDisplay(Display *display);
extern int TkGetDisplayOf(Tcl_Interp *interp, int objc,
    Tcl_Obj *const objv[], Tk_Window *tkwinPtr);
extern TkWindow * TkGetFocusWin(TkWindow *winPtr);
extern int TkGetInterpNames(Tcl_Interp *interp, Tk_Window tkwin);
extern int TkGetMiterPoints(double p1[], double p2[],
    double p3[], double width, double m1[],
    double m2[]);
extern void TkGetPointerCoords(Tk_Window tkwin, int *xPtr,
    int *yPtr);
extern void TkGetServerInfo(Tcl_Interp *interp, Tk_Window tkwin);
extern void TkGrabDeadWindow(TkWindow *winPtr);
extern int TkGrabState(TkWindow *winPtr);
extern void TkIncludePoint(Tk_Item *itemPtr, double *pointPtr);
extern void TkInOutEvents(XEvent *eventPtr, TkWindow *sourcePtr,
    TkWindow *destPtr, int leaveType,
    int enterType, Tcl_QueuePosition position);
extern void TkInstallFrameMenu(Tk_Window tkwin);
extern char * TkKeysymToString(KeySym keysym);
extern int TkLineToArea(double end1Ptr[], double end2Ptr[],
    double rectPtr[]);
extern double TkLineToPoint(double end1Ptr[], double end2Ptr[],
    double pointPtr[]);
extern int TkMakeBezierCurve(Tk_Canvas canvas, double *pointPtr,
    int numPoints, int numSteps,
    XPoint xPoints[], double dblPoints[]);
extern void TkMakeBezierPostscript(Tcl_Interp *interp,
    Tk_Canvas canvas, double *pointPtr,
    int numPoints);
extern void TkOptionClassChanged(TkWindow *winPtr);
extern void TkOptionDeadWindow(TkWindow *winPtr);
extern int TkOvalToArea(double *ovalPtr, double *rectPtr);
extern double TkOvalToPoint(double ovalPtr[], double width,
    int filled, double pointPtr[]);
extern int TkpChangeFocus(TkWindow *winPtr, int force);
extern void TkpCloseDisplay(TkDisplay *dispPtr);
extern void TkpClaimFocus(TkWindow *topLevelPtr, int force);
extern void TkpDisplayWarning(const char *msg, const char *title);
extern void TkpGetAppName(Tcl_Interp *interp, Tcl_DString *name);
extern TkWindow * TkpGetOtherWindow(TkWindow *winPtr);
extern TkWindow * TkpGetWrapperWindow(TkWindow *winPtr);
extern int TkpInit(Tcl_Interp *interp);
extern void TkpInitializeMenuBindings(Tcl_Interp *interp,
    Tk_BindingTable bindingTable);
extern void TkpMakeContainer(Tk_Window tkwin);
extern void TkpMakeMenuWindow(Tk_Window tkwin, int transient);
extern Window TkpMakeWindow(TkWindow *winPtr, Window parent);
extern void TkpMenuNotifyToplevelCreate(Tcl_Interp *interp1,
    char *menuName);
extern TkDisplay * TkpOpenDisplay(const char *display_name);
extern int TkPointerEvent(XEvent *eventPtr, TkWindow *winPtr);
extern int TkPolygonToArea(double *polyPtr, int numPoints,
    double *rectPtr);
extern double TkPolygonToPoint(double *polyPtr, int numPoints,
    double *pointPtr);
extern int TkPositionInTree(TkWindow *winPtr, TkWindow *treePtr);
extern void TkpRedirectKeyEvent(TkWindow *winPtr,
    XEvent *eventPtr);
extern void TkpSetMainMenubar(Tcl_Interp *interp,
    Tk_Window tkwin, char *menuName);
extern int TkpUseWindow(Tcl_Interp *interp, Tk_Window tkwin,
    const char *string);
extern int TkpWindowWasRecentlyDeleted(Window win,
    TkDisplay *dispPtr);
extern void TkQueueEventForAllChildren(TkWindow *winPtr,
    XEvent *eventPtr);
extern int TkReadBitmapFile(Display *display, Drawable d,
    const char *filename,
    unsigned int *width_return,
    unsigned int *height_return,
    Pixmap *bitmap_return, int *x_hot_return,
    int *y_hot_return);
extern int TkScrollWindow(Tk_Window tkwin, GC gc, int x, int y,
    int width, int height, int dx, int dy,
    TkRegion damageRgn);
extern void TkSelDeadWindow(TkWindow *winPtr);
extern void TkSelEventProc(Tk_Window tkwin, XEvent *eventPtr);
extern void TkSelInit(Tk_Window tkwin);
extern void TkSelPropProc(XEvent *eventPtr);
extern void TkSetWindowMenuBar(Tcl_Interp *interp,
    Tk_Window tkwin, char *oldMenuName,
    char *menuName);
extern KeySym TkStringToKeysym(char *name);
extern int TkThickPolyLineToArea(double *coordPtr,
    int numPoints, double width, int capStyle,
    int joinStyle, double *rectPtr);
extern void TkWmAddToColormapWindows(TkWindow *winPtr);
extern void TkWmDeadWindow(TkWindow *winPtr);
extern TkWindow * TkWmFocusToplevel(TkWindow *winPtr);
extern void TkWmMapWindow(TkWindow *winPtr);
extern void TkWmNewWindow(TkWindow *winPtr);
extern void TkWmProtocolEventProc(TkWindow *winPtr,
    XEvent *evenvPtr);
extern void TkWmRemoveFromColormapWindows(TkWindow *winPtr);
extern void TkWmRestackToplevel(TkWindow *winPtr, int aboveBelow,
    TkWindow *otherPtr);
extern void TkWmSetClass(TkWindow *winPtr);
extern void TkWmUnmapWindow(TkWindow *winPtr);
extern Tcl_Obj * TkDebugBitmap(Tk_Window tkwin, char *name);
extern Tcl_Obj * TkDebugBorder(Tk_Window tkwin, char *name);
extern Tcl_Obj * TkDebugCursor(Tk_Window tkwin, char *name);
extern Tcl_Obj * TkDebugColor(Tk_Window tkwin, char *name);
extern Tcl_Obj * TkDebugConfig(Tcl_Interp *interp,
    Tk_OptionTable table);
extern Tcl_Obj * TkDebugFont(Tk_Window tkwin, char *name);
extern int TkFindStateNumObj(Tcl_Interp *interp,
    Tcl_Obj *optionPtr, const TkStateMap *mapPtr,
    Tcl_Obj *keyPtr);
extern Tcl_HashTable * TkGetBitmapPredefTable(void);
extern TkDisplay * TkGetDisplayList(void);
extern TkMainInfo * TkGetMainInfoList(void);
extern int TkGetWindowFromObj(Tcl_Interp *interp,
    Tk_Window tkwin, Tcl_Obj *objPtr,
    Tk_Window *windowPtr);
extern char * TkpGetString(TkWindow *winPtr, XEvent *eventPtr,
    Tcl_DString *dsPtr);
extern void TkpGetSubFonts(Tcl_Interp *interp, Tk_Font tkfont);
extern Tcl_Obj * TkpGetSystemDefault(Tk_Window tkwin,
    const char *dbName, const char *className);
extern void TkpMenuThreadInit(void);
extern void TkClipBox(TkRegion rgn, XRectangle *rect_return);
extern TkRegion TkCreateRegion(void);
extern void TkDestroyRegion(TkRegion rgn);
extern void TkIntersectRegion(TkRegion sra, TkRegion srcb,
    TkRegion dr_return);
extern int TkRectInRegion(TkRegion rgn, int x, int y,
    unsigned int width, unsigned int height);
extern void TkSetRegion(Display *display, GC gc, TkRegion rgn);
extern void TkUnionRectWithRegion(XRectangle *rect, TkRegion src,
    TkRegion dr_return);
extern Pixmap TkpCreateNativeBitmap(Display *display,
    const char *source);
extern void TkpDefineNativeBitmaps(void);
extern Pixmap TkpGetNativeAppBitmap(Display *display,
    const char *name, int *width, int *height);
extern void TkpDrawHighlightBorder(Tk_Window tkwin, GC fgGC,
    GC bgGC, int highlightWidth,
    Drawable drawable);
extern void TkSetFocusWin(TkWindow *winPtr, int force);
extern void TkpSetKeycodeAndState(Tk_Window tkwin, KeySym keySym,
    XEvent *eventPtr);
extern KeySym TkpGetKeySym(TkDisplay *dispPtr, XEvent *eventPtr);
extern void TkpInitKeymapInfo(TkDisplay *dispPtr);
extern TkRegion TkPhotoGetValidRegion(Tk_PhotoHandle handle);
extern TkWindow ** TkWmStackorderToplevel(TkWindow *parentPtr);
extern void TkFocusFree(TkMainInfo *mainPtr);
extern void TkClipCleanup(TkDisplay *dispPtr);
extern void TkGCCleanup(TkDisplay *dispPtr);
extern void TkSubtractRegion(TkRegion sra, TkRegion srcb,
    TkRegion dr_return);
extern void TkStylePkgInit(TkMainInfo *mainPtr);
extern void TkStylePkgFree(TkMainInfo *mainPtr);
extern Tk_Window TkToplevelWindowForCommand(Tcl_Interp *interp,
    const char *cmdName);
extern const Tk_OptionSpec * TkGetOptionSpec(const char *name,
    Tk_OptionTable optionTable);
extern int TkMakeRawCurve(Tk_Canvas canvas, double *pointPtr,
    int numPoints, int numSteps,
    XPoint xPoints[], double dblPoints[]);
extern void TkMakeRawCurvePostscript(Tcl_Interp *interp,
    Tk_Canvas canvas, double *pointPtr,
    int numPoints);
extern void TkpDrawFrame(Tk_Window tkwin, Tk_3DBorder border,
    int highlightWidth, int borderWidth,
    int relief);
extern void TkCreateThreadExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
extern void TkDeleteThreadExitHandler(Tcl_ExitProc *proc,
    ClientData clientData);
extern int TkpTestembedCmd(ClientData clientData,
    Tcl_Interp *interp, int argc,
    const char **argv);
extern int TkpTesttextCmd(ClientData dummy, Tcl_Interp *interp,
    int argc, const char **argv);
extern int TkStateParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkStatePrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern int TkCanvasDashParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkCanvasDashPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern int TkOffsetParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkOffsetPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern int TkPixelParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkPixelPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern int TkOrientParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkOrientPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
extern int TkSmoothParseProc(ClientData clientData,
    Tcl_Interp *interp, Tk_Window tkwin,
    const char *value, char *widgRec, int offset);
extern char * TkSmoothPrintProc(ClientData clientData,
    Tk_Window tkwin, char *widgRec, int offset,
    Tcl_FreeProc **freeProcPtr);
typedef struct TkIntStubs {
    int magic;
    struct TkIntStubHooks *hooks;
    TkWindow * (*tkAllocWindow) (TkDisplay *dispPtr, int screenNum, TkWindow *parentPtr);
    void (*tkBezierPoints) (double control[], int numSteps, double *coordPtr);
    void (*tkBezierScreenPoints) (Tk_Canvas canvas, double control[], int numSteps, XPoint *xPointPtr);
    void (*tkBindDeadWindow) (TkWindow *winPtr);
    void (*tkBindEventProc) (TkWindow *winPtr, XEvent *eventPtr);
    void (*tkBindFree) (TkMainInfo *mainPtr);
    void (*tkBindInit) (TkMainInfo *mainPtr);
    void (*tkChangeEventWindow) (XEvent *eventPtr, TkWindow *winPtr);
    int (*tkClipInit) (Tcl_Interp *interp, TkDisplay *dispPtr);
    void (*tkComputeAnchor) (Tk_Anchor anchor, Tk_Window tkwin, int padX, int padY, int innerWidth, int innerHeight, int *xPtr, int *yPtr);
    int (*tkCopyAndGlobalEval) (Tcl_Interp *interp, char *script);
    unsigned long (*tkCreateBindingProcedure) (Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventString, TkBindEvalProc *evalProc, TkBindFreeProc *freeProc, ClientData clientData);
    TkCursor * (*tkCreateCursorFromData) (Tk_Window tkwin, const char *source, const char *mask, int width, int height, int xHot, int yHot, XColor fg, XColor bg);
    int (*tkCreateFrame) (ClientData clientData, Tcl_Interp *interp, int argc, char **argv, int toplevel, char *appName);
    Tk_Window (*tkCreateMainWindow) (Tcl_Interp *interp, const char *screenName, char *baseName);
    Time (*tkCurrentTime) (TkDisplay *dispPtr);
    void (*tkDeleteAllImages) (TkMainInfo *mainPtr);
    void (*tkDoConfigureNotify) (TkWindow *winPtr);
    void (*tkDrawInsetFocusHighlight) (Tk_Window tkwin, GC gc, int width, Drawable drawable, int padding);
    void (*tkEventDeadWindow) (TkWindow *winPtr);
    void (*tkFillPolygon) (Tk_Canvas canvas, double *coordPtr, int numPoints, Display *display, Drawable drawable, GC gc, GC outlineGC);
    int (*tkFindStateNum) (Tcl_Interp *interp, const char *option, const TkStateMap *mapPtr, const char *strKey);
    char * (*tkFindStateString) (const TkStateMap *mapPtr, int numKey);
    void (*tkFocusDeadWindow) (TkWindow *winPtr);
    int (*tkFocusFilterEvent) (TkWindow *winPtr, XEvent *eventPtr);
    TkWindow * (*tkFocusKeyEvent) (TkWindow *winPtr, XEvent *eventPtr);
    void (*tkFontPkgInit) (TkMainInfo *mainPtr);
    void (*tkFontPkgFree) (TkMainInfo *mainPtr);
    void (*tkFreeBindingTags) (TkWindow *winPtr);
    void (*tkpFreeCursor) (TkCursor *cursorPtr);
    char * (*tkGetBitmapData) (Tcl_Interp *interp, char *string, char *fileName, int *widthPtr, int *heightPtr, int *hotXPtr, int *hotYPtr);
    void (*tkGetButtPoints) (double p1[], double p2[], double width, int project, double m1[], double m2[]);
    TkCursor * (*tkGetCursorByName) (Tcl_Interp *interp, Tk_Window tkwin, Tk_Uid string);
    const char * (*tkGetDefaultScreenName) (Tcl_Interp *interp, const char *screenName);
    TkDisplay * (*tkGetDisplay) (Display *display);
    int (*tkGetDisplayOf) (Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], Tk_Window *tkwinPtr);
    TkWindow * (*tkGetFocusWin) (TkWindow *winPtr);
    int (*tkGetInterpNames) (Tcl_Interp *interp, Tk_Window tkwin);
    int (*tkGetMiterPoints) (double p1[], double p2[], double p3[], double width, double m1[], double m2[]);
    void (*tkGetPointerCoords) (Tk_Window tkwin, int *xPtr, int *yPtr);
    void (*tkGetServerInfo) (Tcl_Interp *interp, Tk_Window tkwin);
    void (*tkGrabDeadWindow) (TkWindow *winPtr);
    int (*tkGrabState) (TkWindow *winPtr);
    void (*tkIncludePoint) (Tk_Item *itemPtr, double *pointPtr);
    void (*tkInOutEvents) (XEvent *eventPtr, TkWindow *sourcePtr, TkWindow *destPtr, int leaveType, int enterType, Tcl_QueuePosition position);
    void (*tkInstallFrameMenu) (Tk_Window tkwin);
    char * (*tkKeysymToString) (KeySym keysym);
    int (*tkLineToArea) (double end1Ptr[], double end2Ptr[], double rectPtr[]);
    double (*tkLineToPoint) (double end1Ptr[], double end2Ptr[], double pointPtr[]);
    int (*tkMakeBezierCurve) (Tk_Canvas canvas, double *pointPtr, int numPoints, int numSteps, XPoint xPoints[], double dblPoints[]);
    void (*tkMakeBezierPostscript) (Tcl_Interp *interp, Tk_Canvas canvas, double *pointPtr, int numPoints);
    void (*tkOptionClassChanged) (TkWindow *winPtr);
    void (*tkOptionDeadWindow) (TkWindow *winPtr);
    int (*tkOvalToArea) (double *ovalPtr, double *rectPtr);
    double (*tkOvalToPoint) (double ovalPtr[], double width, int filled, double pointPtr[]);
    int (*tkpChangeFocus) (TkWindow *winPtr, int force);
    void (*tkpCloseDisplay) (TkDisplay *dispPtr);
    void (*tkpClaimFocus) (TkWindow *topLevelPtr, int force);
    void (*tkpDisplayWarning) (const char *msg, const char *title);
    void (*tkpGetAppName) (Tcl_Interp *interp, Tcl_DString *name);
    TkWindow * (*tkpGetOtherWindow) (TkWindow *winPtr);
    TkWindow * (*tkpGetWrapperWindow) (TkWindow *winPtr);
    int (*tkpInit) (Tcl_Interp *interp);
    void (*tkpInitializeMenuBindings) (Tcl_Interp *interp, Tk_BindingTable bindingTable);
    void (*tkpMakeContainer) (Tk_Window tkwin);
    void (*tkpMakeMenuWindow) (Tk_Window tkwin, int transient);
    Window (*tkpMakeWindow) (TkWindow *winPtr, Window parent);
    void (*tkpMenuNotifyToplevelCreate) (Tcl_Interp *interp1, char *menuName);
    TkDisplay * (*tkpOpenDisplay) (const char *display_name);
    int (*tkPointerEvent) (XEvent *eventPtr, TkWindow *winPtr);
    int (*tkPolygonToArea) (double *polyPtr, int numPoints, double *rectPtr);
    double (*tkPolygonToPoint) (double *polyPtr, int numPoints, double *pointPtr);
    int (*tkPositionInTree) (TkWindow *winPtr, TkWindow *treePtr);
    void (*tkpRedirectKeyEvent) (TkWindow *winPtr, XEvent *eventPtr);
    void (*tkpSetMainMenubar) (Tcl_Interp *interp, Tk_Window tkwin, char *menuName);
    int (*tkpUseWindow) (Tcl_Interp *interp, Tk_Window tkwin, const char *string);
    int (*tkpWindowWasRecentlyDeleted) (Window win, TkDisplay *dispPtr);
    void (*tkQueueEventForAllChildren) (TkWindow *winPtr, XEvent *eventPtr);
    int (*tkReadBitmapFile) (Display *display, Drawable d, const char *filename, unsigned int *width_return, unsigned int *height_return, Pixmap *bitmap_return, int *x_hot_return, int *y_hot_return);
    int (*tkScrollWindow) (Tk_Window tkwin, GC gc, int x, int y, int width, int height, int dx, int dy, TkRegion damageRgn);
    void (*tkSelDeadWindow) (TkWindow *winPtr);
    void (*tkSelEventProc) (Tk_Window tkwin, XEvent *eventPtr);
    void (*tkSelInit) (Tk_Window tkwin);
    void (*tkSelPropProc) (XEvent *eventPtr);
    void *reserved84;
    void (*tkSetWindowMenuBar) (Tcl_Interp *interp, Tk_Window tkwin, char *oldMenuName, char *menuName);
    KeySym (*tkStringToKeysym) (char *name);
    int (*tkThickPolyLineToArea) (double *coordPtr, int numPoints, double width, int capStyle, int joinStyle, double *rectPtr);
    void (*tkWmAddToColormapWindows) (TkWindow *winPtr);
    void (*tkWmDeadWindow) (TkWindow *winPtr);
    TkWindow * (*tkWmFocusToplevel) (TkWindow *winPtr);
    void (*tkWmMapWindow) (TkWindow *winPtr);
    void (*tkWmNewWindow) (TkWindow *winPtr);
    void (*tkWmProtocolEventProc) (TkWindow *winPtr, XEvent *evenvPtr);
    void (*tkWmRemoveFromColormapWindows) (TkWindow *winPtr);
    void (*tkWmRestackToplevel) (TkWindow *winPtr, int aboveBelow, TkWindow *otherPtr);
    void (*tkWmSetClass) (TkWindow *winPtr);
    void (*tkWmUnmapWindow) (TkWindow *winPtr);
    Tcl_Obj * (*tkDebugBitmap) (Tk_Window tkwin, char *name);
    Tcl_Obj * (*tkDebugBorder) (Tk_Window tkwin, char *name);
    Tcl_Obj * (*tkDebugCursor) (Tk_Window tkwin, char *name);
    Tcl_Obj * (*tkDebugColor) (Tk_Window tkwin, char *name);
    Tcl_Obj * (*tkDebugConfig) (Tcl_Interp *interp, Tk_OptionTable table);
    Tcl_Obj * (*tkDebugFont) (Tk_Window tkwin, char *name);
    int (*tkFindStateNumObj) (Tcl_Interp *interp, Tcl_Obj *optionPtr, const TkStateMap *mapPtr, Tcl_Obj *keyPtr);
    Tcl_HashTable * (*tkGetBitmapPredefTable) (void);
    TkDisplay * (*tkGetDisplayList) (void);
    TkMainInfo * (*tkGetMainInfoList) (void);
    int (*tkGetWindowFromObj) (Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, Tk_Window *windowPtr);
    char * (*tkpGetString) (TkWindow *winPtr, XEvent *eventPtr, Tcl_DString *dsPtr);
    void (*tkpGetSubFonts) (Tcl_Interp *interp, Tk_Font tkfont);
    Tcl_Obj * (*tkpGetSystemDefault) (Tk_Window tkwin, const char *dbName, const char *className);
    void (*tkpMenuThreadInit) (void);
    void *reserved113;
    void (*tkClipBox) (TkRegion rgn, XRectangle *rect_return);
    void *reserved114;
    TkRegion (*tkCreateRegion) (void);
    void *reserved115;
    void (*tkDestroyRegion) (TkRegion rgn);
    void *reserved116;
    void (*tkIntersectRegion) (TkRegion sra, TkRegion srcb, TkRegion dr_return);
    void *reserved117;
    int (*tkRectInRegion) (TkRegion rgn, int x, int y, unsigned int width, unsigned int height);
    void *reserved118;
    void (*tkSetRegion) (Display *display, GC gc, TkRegion rgn);
    void *reserved119;
    void (*tkUnionRectWithRegion) (XRectangle *rect, TkRegion src, TkRegion dr_return);
    void *reserved120;
    void *reserved121;
    Pixmap (*tkpCreateNativeBitmap) (Display *display, const char *source);
    void *reserved122;
    void (*tkpDefineNativeBitmaps) (void);
    void *reserved123;
    void *reserved124;
    Pixmap (*tkpGetNativeAppBitmap) (Display *display, const char *name, int *width, int *height);
    void *reserved125;
    void *reserved126;
    void *reserved127;
    void *reserved128;
    void *reserved129;
    void *reserved130;
    void *reserved131;
    void *reserved132;
    void *reserved133;
    void *reserved134;
    void (*tkpDrawHighlightBorder) (Tk_Window tkwin, GC fgGC, GC bgGC, int highlightWidth, Drawable drawable);
    void (*tkSetFocusWin) (TkWindow *winPtr, int force);
    void (*tkpSetKeycodeAndState) (Tk_Window tkwin, KeySym keySym, XEvent *eventPtr);
    KeySym (*tkpGetKeySym) (TkDisplay *dispPtr, XEvent *eventPtr);
    void (*tkpInitKeymapInfo) (TkDisplay *dispPtr);
    TkRegion (*tkPhotoGetValidRegion) (Tk_PhotoHandle handle);
    TkWindow ** (*tkWmStackorderToplevel) (TkWindow *parentPtr);
    void (*tkFocusFree) (TkMainInfo *mainPtr);
    void (*tkClipCleanup) (TkDisplay *dispPtr);
    void (*tkGCCleanup) (TkDisplay *dispPtr);
    void *reserved145;
    void (*tkSubtractRegion) (TkRegion sra, TkRegion srcb, TkRegion dr_return);
    void (*tkStylePkgInit) (TkMainInfo *mainPtr);
    void (*tkStylePkgFree) (TkMainInfo *mainPtr);
    Tk_Window (*tkToplevelWindowForCommand) (Tcl_Interp *interp, const char *cmdName);
    const Tk_OptionSpec * (*tkGetOptionSpec) (const char *name, Tk_OptionTable optionTable);
    int (*tkMakeRawCurve) (Tk_Canvas canvas, double *pointPtr, int numPoints, int numSteps, XPoint xPoints[], double dblPoints[]);
    void (*tkMakeRawCurvePostscript) (Tcl_Interp *interp, Tk_Canvas canvas, double *pointPtr, int numPoints);
    void (*tkpDrawFrame) (Tk_Window tkwin, Tk_3DBorder border, int highlightWidth, int borderWidth, int relief);
    void (*tkCreateThreadExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    void (*tkDeleteThreadExitHandler) (Tcl_ExitProc *proc, ClientData clientData);
    void *reserved155;
    int (*tkpTestembedCmd) (ClientData clientData, Tcl_Interp *interp, int argc, const char **argv);
    int (*tkpTesttextCmd) (ClientData dummy, Tcl_Interp *interp, int argc, const char **argv);
    void *reserved158;
    void *reserved159;
    void *reserved160;
    void *reserved161;
    void *reserved162;
    void *reserved163;
    void *reserved164;
    void *reserved165;
    void *reserved166;
    void *reserved167;
    void *reserved168;
    int (*tkStateParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkStatePrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    int (*tkCanvasDashParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkCanvasDashPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    int (*tkOffsetParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkOffsetPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    int (*tkPixelParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkPixelPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    int (*tkOrientParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkOrientPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
    int (*tkSmoothParseProc) (ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec, int offset);
    char * (*tkSmoothPrintProc) (ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr);
} TkIntStubs;
extern TkIntStubs *tkIntStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
extern int Ttk_Init(Tcl_Interp *interp);
extern int Tk_BellObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_BindObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_BindtagsObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ButtonObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_CanvasObjCmd(ClientData clientData,
       Tcl_Interp *interp, int argc,
       Tcl_Obj *const objv[]);
extern int Tk_CheckbuttonObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ClipboardObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ChooseColorObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ChooseDirectoryObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ChooseFontObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_DestroyObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_EntryObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_EventObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_FrameObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_FocusObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_FontObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_GetOpenFileObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_GetSaveFileObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_GrabObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_GridObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ImageObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_LabelObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_LabelframeObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ListboxObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_LowerObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_MenubuttonObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_MessageBoxObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_MessageObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_PanedWindowObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_OptionObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_PackObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_PlaceObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_RadiobuttonObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_RaiseObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ScaleObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ScrollbarCmd(ClientData clientData,
       Tcl_Interp *interp, int argc, const char **argv);
extern int Tk_SelectionObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_SendCmd(ClientData clientData,
       Tcl_Interp *interp, int argc, const char **argv);
extern int Tk_SendObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_SpinboxObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_TextObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_TkObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_TkwaitObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_ToplevelObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_UpdateObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_WinfoObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
extern int Tk_WmObjCmd(ClientData clientData, Tcl_Interp *interp,
       int objc, Tcl_Obj *const objv[]);
extern int Tk_GetDoublePixelsFromObj(Tcl_Interp *interp,
       Tk_Window tkwin, Tcl_Obj *objPtr,
       double *doublePtr);
extern void TkEventInit(void);
extern void TkRegisterObjTypes(void);
extern int TkCreateMenuCmd(Tcl_Interp *interp);
extern int TkDeadAppCmd(ClientData clientData,
       Tcl_Interp *interp, int argc, const char **argv);
extern int TkCanvasGetCoordObj(Tcl_Interp *interp,
       Tk_Canvas canvas, Tcl_Obj *obj,
       double *doublePtr);
extern int TkGetDoublePixels(Tcl_Interp *interp, Tk_Window tkwin,
       const char *string, double *doublePtr);
extern int TkPostscriptImage(Tcl_Interp *interp, Tk_Window tkwin,
       Tk_PostscriptInfo psInfo, XImage *ximage,
       int x, int y, int width, int height);
extern void TkMapTopFrame(Tk_Window tkwin);
extern XEvent * TkpGetBindingXEvent(Tcl_Interp *interp);
extern void TkCreateExitHandler(Tcl_ExitProc *proc,
       ClientData clientData);
extern void TkDeleteExitHandler(Tcl_ExitProc *proc,
       ClientData clientData);
extern Tcl_ExitProc TkFinalize;
extern Tcl_ExitProc TkFinalizeThread;
extern void TkpBuildRegionFromAlphaData(TkRegion region,
       unsigned x, unsigned y, unsigned width,
       unsigned height, unsigned char *dataPtr,
       unsigned pixelStride, unsigned lineStride);
extern void TkPrintPadAmount(Tcl_Interp *interp,
       char *buffer, int pad1, int pad2);
extern int TkParsePadAmount(Tcl_Interp *interp,
       Tk_Window tkwin, Tcl_Obj *objPtr,
       int *pad1Ptr, int *pad2Ptr);
extern void TkFocusSplit(TkWindow *winPtr);
extern void TkFocusJoin(TkWindow *winPtr);
extern int TkpAlwaysShowSelection(Tk_Window tkwin);
extern void TkpDrawCharsInContext(Display * display,
       Drawable drawable, GC gc, Tk_Font tkfont,
       const char *source, int numBytes, int rangeStart,
       int rangeLength, int x, int y);
extern int TkpMeasureCharsInContext(Tk_Font tkfont,
       const char *source, int numBytes, int rangeStart,
       int rangeLength, int maxLength, int flags,
       int *lengthPtr);
extern void TkUnderlineCharsInContext(Display *display,
       Drawable drawable, GC gc, Tk_Font tkfont,
       const char *string, int numBytes, int x, int y,
       int firstByte, int lastByte);
extern void TkpGetFontAttrsForChar(Tk_Window tkwin, Tk_Font tkfont,
       Tcl_UniChar c, struct TkFontAttributes *faPtr);
extern int TkBackgroundEvalObjv(Tcl_Interp *interp,
       int objc, Tcl_Obj *const *objv, int flags);
extern int TkUnsupported1ObjCmd(ClientData clientData,
       Tcl_Interp *interp, int objc,
       Tcl_Obj *const objv[]);
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT
#define _TKINTPLATDECLS 
extern void TkGenerateActivateEvents(TkWindow *winPtr,
    int active);
extern void TkPointerDeadWindow(TkWindow *winPtr);
extern void TkpSetCapture(TkWindow *winPtr);
extern void TkpSetCursor(TkpCursor cursor);
extern void TkpWmSetState(TkWindow *winPtr, int state);
extern void TkAboutDlg(void);
extern unsigned int TkMacOSXButtonKeyState(void);
extern void TkMacOSXClearMenubarActive(void);
extern int TkMacOSXDispatchMenuEvent(int menuID, int index);
extern void TkMacOSXInstallCursor(int resizeOverride);
extern void TkMacOSXHandleTearoffMenu(void);
extern int TkMacOSXDoHLEvent(void *theEvent);
extern Window TkMacOSXGetXWindow(void *macWinPtr);
extern int TkMacOSXGrowToplevel(void *whichWindow, XPoint start);
extern void TkMacOSXHandleMenuSelect(short theMenu,
    unsigned short theItem, int optionKeyPressed);
typedef struct TkWindowPrivate MacDrawable;   /* definido em tk_onda13_int.h */
extern void TkMacOSXInvalidateWindow(MacDrawable *macWin,
    int flag);
extern int TkMacOSXIsCharacterMissing(Tk_Font tkfont,
    unsigned int searchChar);
extern void TkMacOSXMakeRealWindowExist(TkWindow *winPtr);
extern void * TkMacOSXMakeStippleMap(Drawable d1, Drawable d2);
extern void TkMacOSXMenuClick(void);
extern void TkMacOSXRegisterOffScreenWindow(Window window,
    void *portPtr);
extern int TkMacOSXResizable(TkWindow *winPtr);
extern void TkMacOSXSetHelpMenuItemCount(void);
extern void TkMacOSXSetScrollbarGrow(TkWindow *winPtr, int flag);
extern void TkMacOSXSetUpClippingRgn(Drawable drawable);
extern void TkMacOSXSetUpGraphicsPort(GC gc, void *destPort);
extern void TkMacOSXUpdateClipRgn(TkWindow *winPtr);
extern void TkMacOSXUnregisterMacWindow(void *portPtr);
extern int TkMacOSXUseMenuID(short macID);
extern TkRegion TkMacOSXVisableClipRgn(TkWindow *winPtr);
extern void TkMacOSXWinBounds(TkWindow *winPtr, void *geometry);
extern void TkMacOSXWindowOffset(void *wRef, int *xOffset,
    int *yOffset);
extern int TkSetMacColor(unsigned long pixel, void *macColor);
extern void TkSetWMName(TkWindow *winPtr, Tk_Uid titleUid);
extern void TkSuspendClipboard(void);
extern int TkMacOSXZoomToplevel(void *whichWindow,
    short zoomPart);
extern Tk_Window Tk_TopCoordsToWindow(Tk_Window tkwin, int rootX,
    int rootY, int *newX, int *newY);
extern MacDrawable * TkMacOSXContainerId(TkWindow *winPtr);
extern MacDrawable * TkMacOSXGetHostToplevel(TkWindow *winPtr);
extern void TkMacOSXPreprocessMenu(void);
extern int TkpIsWindowFloating(void *window);
extern Tk_Window TkMacOSXGetCapture(void);
extern Window TkGetTransientMaster(TkWindow *winPtr);
extern int TkGenerateButtonEvent(int x, int y, Window window,
    unsigned int state);
extern void TkGenWMDestroyEvent(Tk_Window tkwin);
extern unsigned long TkpGetMS(void);
typedef struct TkIntPlatStubs {
    int magic;
    struct TkIntPlatStubHooks *hooks;
    void (*tkGenerateActivateEvents) (TkWindow *winPtr, int active);
    void *reserved1;
    void *reserved2;
    void (*tkPointerDeadWindow) (TkWindow *winPtr);
    void (*tkpSetCapture) (TkWindow *winPtr);
    void (*tkpSetCursor) (TkpCursor cursor);
    void (*tkpWmSetState) (TkWindow *winPtr, int state);
    void (*tkAboutDlg) (void);
    unsigned int (*tkMacOSXButtonKeyState) (void);
    void (*tkMacOSXClearMenubarActive) (void);
    int (*tkMacOSXDispatchMenuEvent) (int menuID, int index);
    void (*tkMacOSXInstallCursor) (int resizeOverride);
    void (*tkMacOSXHandleTearoffMenu) (void);
    void *reserved13;
    int (*tkMacOSXDoHLEvent) (void *theEvent);
    void *reserved15;
    Window (*tkMacOSXGetXWindow) (void *macWinPtr);
    int (*tkMacOSXGrowToplevel) (void *whichWindow, XPoint start);
    void (*tkMacOSXHandleMenuSelect) (short theMenu, unsigned short theItem, int optionKeyPressed);
    void *reserved19;
    void *reserved20;
    void (*tkMacOSXInvalidateWindow) (MacDrawable *macWin, int flag);
    int (*tkMacOSXIsCharacterMissing) (Tk_Font tkfont, unsigned int searchChar);
    void (*tkMacOSXMakeRealWindowExist) (TkWindow *winPtr);
    void * (*tkMacOSXMakeStippleMap) (Drawable d1, Drawable d2);
    void (*tkMacOSXMenuClick) (void);
    void (*tkMacOSXRegisterOffScreenWindow) (Window window, void *portPtr);
    int (*tkMacOSXResizable) (TkWindow *winPtr);
    void (*tkMacOSXSetHelpMenuItemCount) (void);
    void (*tkMacOSXSetScrollbarGrow) (TkWindow *winPtr, int flag);
    void (*tkMacOSXSetUpClippingRgn) (Drawable drawable);
    void (*tkMacOSXSetUpGraphicsPort) (GC gc, void *destPort);
    void (*tkMacOSXUpdateClipRgn) (TkWindow *winPtr);
    void (*tkMacOSXUnregisterMacWindow) (void *portPtr);
    int (*tkMacOSXUseMenuID) (short macID);
    TkRegion (*tkMacOSXVisableClipRgn) (TkWindow *winPtr);
    void (*tkMacOSXWinBounds) (TkWindow *winPtr, void *geometry);
    void (*tkMacOSXWindowOffset) (void *wRef, int *xOffset, int *yOffset);
    int (*tkSetMacColor) (unsigned long pixel, void *macColor);
    void (*tkSetWMName) (TkWindow *winPtr, Tk_Uid titleUid);
    void (*tkSuspendClipboard) (void);
    int (*tkMacOSXZoomToplevel) (void *whichWindow, short zoomPart);
    Tk_Window (*tk_TopCoordsToWindow) (Tk_Window tkwin, int rootX, int rootY, int *newX, int *newY);
    MacDrawable * (*tkMacOSXContainerId) (TkWindow *winPtr);
    MacDrawable * (*tkMacOSXGetHostToplevel) (TkWindow *winPtr);
    void (*tkMacOSXPreprocessMenu) (void);
    int (*tkpIsWindowFloating) (void *window);
    Tk_Window (*tkMacOSXGetCapture) (void);
    void *reserved48;
    Window (*tkGetTransientMaster) (TkWindow *winPtr);
    int (*tkGenerateButtonEvent) (int x, int y, Window window, unsigned int state);
    void (*tkGenWMDestroyEvent) (Tk_Window tkwin);
    void *reserved52;
    unsigned long (*tkpGetMS) (void);
} TkIntPlatStubs;
extern TkIntPlatStubs *tkIntPlatStubsPtr;
#undef TCL_STORAGE_CLASS
#define TCL_STORAGE_CLASS DLLIMPORT

#endif
