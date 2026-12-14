/*
 * mOS libSystem — GLUT.framework (GLUT 3.7 com as extensões do macOS, GLE 2.2.8 e a libsmap): o que glut_onda14.c
 * (janelas, laço e estado), glut_onda14_formas.c (sólidos e bule), glut_onda14_fontes.c (fontes bitmap e de traço),
 * gle_onda14.c (extrusões) e smap_onda14.c (mapas esféricos) dividem. Tipos e valores dos headers do SDK
 * (GLUT/glut.h, tube.h, tube_gc.h, glsmap.h, glsmapint.h, glutbitmap.h, glutstroke.h); o desenho é o OpenGL por
 * software do libSystem (gl_*.c) e as quádricas do GLU (glu_mos.c).
 */
#ifndef GLUT_ONDA14_H
#define GLUT_ONDA14_H
#include "sys.h"
#include "libc.h"
#include <math.h>

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef float GLfloat;
typedef double GLdouble;
typedef long GLintptr;
typedef long GLsizeiptr;
#include "gl_proto.h"

double sin(double x);
double atan2(double y, double x);
double acos(double x);
double tan(double x);
void qsort(void *b, size_t n, size_t s, int (*cmp)(const void *, const void *));
int snprintf(char *b, size_t n, const char *fmt, ...);

/* GLU (glu_mos.c, glu_mipmap.c) */
typedef struct GLUquadric GLUquadric;
GLUquadric *gluNewQuadric(void);
void gluDeleteQuadric(GLUquadric *q);
void gluQuadricDrawStyle(GLUquadric *q, GLenum s);
void gluQuadricNormals(GLUquadric *q, GLenum n);
void gluQuadricTexture(GLUquadric *q, GLboolean t);
void gluSphere(GLUquadric *q, double r, int slices, int stacks);
void gluCylinder(GLUquadric *q, double base, double top, double height, int slices, int stacks);
void gluLookAt(double ex, double ey, double ez, double cx, double cy, double cz, double ux, double uy, double uz);
void gluPerspective(double fovy, double aspect, double zn, double zf);
int gluBuild2DMipmaps(GLenum target, GLint comps, GLsizei w, GLsizei h, GLenum fmt, GLenum type, const void *data);

/* constantes do gl.h/glu.h */
#define GL_LINES 0x0001
#define GL_LINE_LOOP 0x0002
#define GL_LINE_STRIP 0x0003
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TRIANGLE_FAN 0x0006
#define GL_QUADS 0x0007
#define GL_QUAD_STRIP 0x0008
#define GL_POLYGON 0x0009
#define GL_FRONT_AND_BACK 0x0408
#define GL_LINE 0x1B01
#define GL_FILL 0x1B02
#define GL_CW 0x0900
#define GL_CCW 0x0901
#define GL_POLYGON_BIT 0x00000008
#define GL_ENABLE_BIT 0x00002000
#define GL_TRANSFORM_BIT 0x00001000
#define GL_VIEWPORT_BIT 0x00000800
#define GL_TEXTURE_BIT 0x00040000
#define GL_LIGHTING_BIT 0x00000040
#define GL_ALL_ATTRIB_BITS 0x000FFFFF
#define GL_CLIENT_PIXEL_STORE_BIT 0x00000001
#define GL_UNPACK_SWAP_BYTES 0x0CF0
#define GL_UNPACK_LSB_FIRST 0x0CF1
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_SKIP_ROWS 0x0CF3
#define GL_UNPACK_SKIP_PIXELS 0x0CF4
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_NORMALIZE 0x0BA1
#define GL_TEXTURE_2D 0x0DE1
#define GL_DEPTH_TEST 0x0B71
#define GL_LIGHTING 0x0B50
#define GL_CULL_FACE 0x0B44
#define GL_BLEND 0x0BE2
#define GL_MODELVIEW 0x1700
#define GL_PROJECTION 0x1701
#define GL_TEXTURE 0x1702
#define GL_RGB 0x1907
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_CLAMP 0x2900
#define GL_REPLACE 0x1E01
#define GL_MODULATE 0x2100
#define GL_TEXTURE_ENV 0x2300
#define GL_TEXTURE_ENV_MODE 0x2200
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_VIEWPORT 0x0BA2
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_SCISSOR_TEST 0x0C11
#define GL_NO_ERROR 0
#define GL_EXTENSIONS 0x1F03
#define GL_VERSION 0x1F02
#define GLU_SMOOTH 100000
#define GLU_LINE 100011
#define GLU_FILL 100012

#define GLUT_PI 3.14159265358979323846
#endif
