// gles_win.h -- OpenGL ES 3's functions on Windows, which has no library to
// link them from: asked of the driver once there is a context (gles_Load).
// Included by gles_device.cpp after <GLES3/gl3.h>.
#ifndef NOLF_GLES_WIN_H
#define NOLF_GLES_WIN_H
#define NOLF_GL_LIST(X) \
    X(glActiveTexture) X(glAttachShader) X(glBindBuffer) X(glBindFramebuffer) X(glBindRenderbuffer) X(glBindTexture) \
    X(glBindVertexArray) X(glBlendFunc) X(glBlendFuncSeparate) X(glFramebufferTexture2D) X(glBlitFramebuffer) X(glBufferData) X(glBufferSubData) \
    X(glCheckFramebufferStatus) X(glClear) X(glClearColor) X(glClearDepthf) X(glClearStencil) X(glColorMask) \
    X(glCompileShader) X(glCompressedTexImage2D) X(glCreateProgram) X(glCreateShader) X(glCullFace) X(glDeleteBuffers) \
    X(glDeleteFramebuffers) X(glDeleteProgram) X(glDeleteRenderbuffers) X(glDeleteShader) X(glDeleteTextures) \
    X(glDeleteVertexArrays) X(glDepthFunc) X(glDepthMask) X(glDepthRangef) X(glDisable) X(glDrawArrays) \
    X(glDrawElements) X(glEnable) X(glEnableVertexAttribArray) X(glFinish) X(glFlush) X(glFramebufferRenderbuffer) X(glFrontFace) \
    X(glGenBuffers) X(glGenFramebuffers) X(glGenRenderbuffers) X(glGenTextures) X(glGenVertexArrays) X(glGetError) \
    X(glGetFloatv) X(glGetIntegerv) X(glGetProgramInfoLog) X(glGetProgramiv) X(glGetShaderInfoLog) X(glGetShaderiv) \
    X(glGetString) X(glGetStringi) X(glGetUniformLocation) X(glInvalidateFramebuffer) X(glLinkProgram) X(glPixelStorei) \
    X(glReadPixels) X(glRenderbufferStorage) X(glRenderbufferStorageMultisample) X(glScissor) X(glShaderSource) \
    X(glTexImage2D) X(glTexParameteri) X(glTexParameterf) X(glUniform4f) X(glGenerateMipmap) X(glTexStorage2D) X(glTexSubImage2D) X(glUniform1f) X(glUniform1i) X(glUniform2f) X(glUniform2fv) \
    X(glUniform3fv) X(glUniform4fv) X(glUniformMatrix3fv) X(glUniformMatrix4fv) X(glUseProgram) X(glVertexAttribPointer) X(glViewport)
#define X(name) static decltype(&::name) p_##name;
NOLF_GL_LIST(X)
#undef X
static const char* gles_Load(void* (*pGet)(const char*))
{
#define X(name) if (!(p_##name = (decltype(p_##name))pGet(#name))) return #name;
    NOLF_GL_LIST(X)
#undef X
    return NULL;
}
#define glActiveTexture p_glActiveTexture
#define glAttachShader p_glAttachShader
#define glBindBuffer p_glBindBuffer
#define glBindFramebuffer p_glBindFramebuffer
#define glBindRenderbuffer p_glBindRenderbuffer
#define glBindTexture p_glBindTexture
#define glBindVertexArray p_glBindVertexArray
#define glBlendFunc p_glBlendFunc
#define glBlendFuncSeparate p_glBlendFuncSeparate
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glBlitFramebuffer p_glBlitFramebuffer
#define glBufferData p_glBufferData
#define glBufferSubData p_glBufferSubData
#define glCheckFramebufferStatus p_glCheckFramebufferStatus
#define glClear p_glClear
#define glClearColor p_glClearColor
#define glClearDepthf p_glClearDepthf
#define glClearStencil p_glClearStencil
#define glColorMask p_glColorMask
#define glCompileShader p_glCompileShader
#define glCompressedTexImage2D p_glCompressedTexImage2D
#define glCreateProgram p_glCreateProgram
#define glCreateShader p_glCreateShader
#define glCullFace p_glCullFace
#define glDeleteBuffers p_glDeleteBuffers
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glDeleteProgram p_glDeleteProgram
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glDeleteShader p_glDeleteShader
#define glDeleteTextures p_glDeleteTextures
#define glDeleteVertexArrays p_glDeleteVertexArrays
#define glDepthFunc p_glDepthFunc
#define glDepthMask p_glDepthMask
#define glDepthRangef p_glDepthRangef
#define glDisable p_glDisable
#define glDrawArrays p_glDrawArrays
#define glDrawElements p_glDrawElements
#define glEnable p_glEnable
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glFinish p_glFinish
#define glFlush p_glFlush
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glFrontFace p_glFrontFace
#define glGenBuffers p_glGenBuffers
#define glGenFramebuffers p_glGenFramebuffers
#define glGenRenderbuffers p_glGenRenderbuffers
#define glGenTextures p_glGenTextures
#define glGenVertexArrays p_glGenVertexArrays
#define glGetError p_glGetError
#define glGetFloatv p_glGetFloatv
#define glGetIntegerv p_glGetIntegerv
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glGetProgramiv p_glGetProgramiv
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glGetShaderiv p_glGetShaderiv
#define glGetString p_glGetString
#define glGetStringi p_glGetStringi
#define glGetUniformLocation p_glGetUniformLocation
#define glInvalidateFramebuffer p_glInvalidateFramebuffer
#define glLinkProgram p_glLinkProgram
#define glPixelStorei p_glPixelStorei
#define glReadPixels p_glReadPixels
#define glRenderbufferStorage p_glRenderbufferStorage
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glScissor p_glScissor
#define glShaderSource p_glShaderSource
#define glTexImage2D p_glTexImage2D
#define glTexParameterf p_glTexParameterf
#define glTexStorage2D p_glTexStorage2D
#define glTexParameteri p_glTexParameteri
#define glUniform4f p_glUniform4f
#define glGenerateMipmap p_glGenerateMipmap
#define glTexSubImage2D p_glTexSubImage2D
#define glUniform1f p_glUniform1f
#define glUniform1i p_glUniform1i
#define glUniform2f p_glUniform2f
#define glUniform2fv p_glUniform2fv
#define glUniform3fv p_glUniform3fv
#define glUniform4fv p_glUniform4fv
#define glUniformMatrix3fv p_glUniformMatrix3fv
#define glUniformMatrix4fv p_glUniformMatrix4fv
#define glUseProgram p_glUseProgram
#define glVertexAttribPointer p_glVertexAttribPointer
#define glViewport p_glViewport
#endif
