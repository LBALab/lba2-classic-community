#pragma once

/* The OpenGL 2.1 / OpenGL ES 2.0 subset the GL renderer uses, declared here
   rather than taken from a system header: those headers live in different
   places on every host and the renderer must not know which host it is on.
   No GL library is linked either. Every entry point, GL 1.1's included, is
   loaded from the context once it is current (GL_LoadEntryPoints in
   RENDER_GL.CPP, through Window_GLProcAddress), which also serves hosts whose
   system GL library exports only GL 1.1. The values are the Khronos
   registry's.

   LBA2_GL_APIENTRY is the entry points' calling convention, a build decision
   (CMake sets it where GL uses one of its own). */

#include <stddef.h>

#ifndef LBA2_GL_APIENTRY
#define LBA2_GL_APIENTRY
#endif

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef double GLdouble;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;
typedef unsigned int GLbitfield;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_ZERO 0
#define GL_ONE 1
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_GEQUAL 0x0206
#define GL_ALWAYS 0x0207
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_TEST 0x0C11
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_ROW_LENGTH_EXT 0x0CF2
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_MAX_TEXTURE_SIZE 0x0D33
#define GL_TEXTURE_2D 0x0DE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_SHORT 0x1402
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_DEPTH_COMPONENT 0x1902
#define GL_RGBA 0x1908
#define GL_LUMINANCE 0x1909
#define GL_LUMINANCE_ALPHA 0x190A
#define GL_EXTENSIONS 0x1F03
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_BGRA 0x80E1
#define GL_BGRA_EXT 0x80E1
#define GL_DEPTH_COMPONENT16 0x81A5
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_TEXTURE2 0x84C2
#define GL_TEXTURE3 0x84C3
#define GL_TEXTURE4 0x84C4
#define GL_TEXTURE5 0x84C5
#define GL_TEXTURE6 0x84C6
#define GL_MAX_RENDERBUFFER_SIZE 0x84E8
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41

/* X(return type, name, parameters): every entry point both dialects share. */
#define LBA2_GL_ENTRY_POINTS(X)                                                                               \
    X(void, glActiveTexture, (GLenum texture))                                                                \
    X(void, glAttachShader, (GLuint program, GLuint shader))                                                  \
    X(void, glBindBuffer, (GLenum target, GLuint buffer))                                                     \
    X(void, glBindFramebuffer, (GLenum target, GLuint framebuffer))                                           \
    X(void, glBindRenderbuffer, (GLenum target, GLuint renderbuffer))                                         \
    X(void, glBindTexture, (GLenum target, GLuint texture))                                                   \
    X(void, glBlendFunc, (GLenum sfactor, GLenum dfactor))                                                    \
    X(void, glBlendFuncSeparate, (GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha))            \
    X(void, glBufferData, (GLenum target, GLsizeiptr size, const void *data, GLenum usage))                   \
    X(void, glBufferSubData, (GLenum target, GLintptr offset, GLsizeiptr size, const void *data))             \
    X(GLenum, glCheckFramebufferStatus, (GLenum target))                                                      \
    X(void, glClear, (GLbitfield mask))                                                                       \
    X(void, glClearColor, (GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha))                          \
    X(void, glCompileShader, (GLuint shader))                                                                 \
    X(void, glCopyTexSubImage2D,                                                                              \
      (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width,             \
       GLsizei height))                                                                                       \
    X(GLuint, glCreateProgram, (void))                                                                        \
    X(GLuint, glCreateShader, (GLenum type))                                                                  \
    X(void, glDeleteBuffers, (GLsizei n, const GLuint *buffers))                                              \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint *framebuffers))                                    \
    X(void, glDeleteProgram, (GLuint program))                                                                \
    X(void, glDeleteRenderbuffers, (GLsizei n, const GLuint *renderbuffers))                                  \
    X(void, glDeleteShader, (GLuint shader))                                                                  \
    X(void, glDeleteTextures, (GLsizei n, const GLuint *textures))                                            \
    X(void, glDepthFunc, (GLenum func))                                                                       \
    X(void, glDepthMask, (GLboolean flag))                                                                    \
    X(void, glDisable, (GLenum cap))                                                                          \
    X(void, glDisableVertexAttribArray, (GLuint index))                                                       \
    X(void, glDrawArrays, (GLenum mode, GLint first, GLsizei count))                                          \
    X(void, glEnable, (GLenum cap))                                                                           \
    X(void, glEnableVertexAttribArray, (GLuint index))                                                        \
    X(void, glFramebufferRenderbuffer,                                                                        \
      (GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer))                     \
    X(void, glFramebufferTexture2D,                                                                           \
      (GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level))                      \
    X(void, glGenBuffers, (GLsizei n, GLuint * buffers))                                                      \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * framebuffers))                                            \
    X(void, glGenRenderbuffers, (GLsizei n, GLuint * renderbuffers))                                          \
    X(void, glGenTextures, (GLsizei n, GLuint * textures))                                                    \
    X(GLint, glGetAttribLocation, (GLuint program, const GLchar *name))                                       \
    X(void, glGetProgramInfoLog, (GLuint program, GLsizei bufSize, GLsizei * length, GLchar * infoLog))       \
    X(void, glGetProgramiv, (GLuint program, GLenum pname, GLint * params))                                   \
    X(void, glGetShaderInfoLog, (GLuint shader, GLsizei bufSize, GLsizei * length, GLchar * infoLog))         \
    X(void, glGetShaderiv, (GLuint shader, GLenum pname, GLint * params))                                     \
    X(GLenum, glGetError, (void))                                                                             \
    X(void, glGetIntegerv, (GLenum pname, GLint * data))                                                      \
    X(const GLubyte *, glGetString, (GLenum name))                                                            \
    X(GLint, glGetUniformLocation, (GLuint program, const GLchar *name))                                      \
    X(void, glLinkProgram, (GLuint program))                                                                  \
    X(void, glPixelStorei, (GLenum pname, GLint param))                                                       \
    X(void, glReadPixels,                                                                                     \
      (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels))            \
    X(void, glRenderbufferStorage, (GLenum target, GLenum internalformat, GLsizei width, GLsizei height))     \
    X(void, glScissor, (GLint x, GLint y, GLsizei width, GLsizei height))                                     \
    X(void, glShaderSource, (GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length)) \
    X(void, glTexImage2D,                                                                                     \
      (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border,         \
       GLenum format, GLenum type, const void *pixels))                                                       \
    X(void, glTexParameteri, (GLenum target, GLenum pname, GLint param))                                      \
    X(void, glTexSubImage2D,                                                                                  \
      (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,               \
       GLenum format, GLenum type, const void *pixels))                                                       \
    X(void, glUniform1f, (GLint location, GLfloat v0))                                                        \
    X(void, glUniform1i, (GLint location, GLint v0))                                                          \
    X(void, glUniform2f, (GLint location, GLfloat v0, GLfloat v1))                                            \
    X(void, glUniform4f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3))                    \
    X(void, glUseProgram, (GLuint program))                                                                   \
    X(void, glVertexAttribPointer,                                                                            \
      (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer))     \
    X(void, glViewport, (GLint x, GLint y, GLsizei width, GLsizei height))

/* The depth clear differs: GLES has only the float form, GL 2.1 only the double. */
#ifdef USE_GLES2
#define LBA2_GL_DIALECT_ENTRY_POINTS(X) X(void, glClearDepthf, (GLfloat depth))
#else
#define LBA2_GL_DIALECT_ENTRY_POINTS(X) X(void, glClearDepth, (GLdouble depth))
#endif
