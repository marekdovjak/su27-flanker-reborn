#include "render/gl/Gl.h"

#include "platform/Platform.h"

#include <string_view>

namespace reborn::render::gl
{
namespace
{
template <typename Function>
bool loadOne(Function& function, const char* name, const char** missing)
{
    function = reinterpret_cast<Function>(platform::glProcAddress(name));
    if (function == nullptr && missing != nullptr)
    {
        *missing = name;
    }
    return function != nullptr;
}

// The shaders' headers: GLSL ES 1.00 as it is on OpenGL ES; on desktop GL's core profile GLSL 3.30 with ES 1.00's
// words defined as its own.
constexpr const char* kEsVertexHeader = "#version 100\n";
constexpr const char* kEsFragmentHeader = "#version 100\n"
                                          "#define fragmentColour gl_FragColor\n";
constexpr const char* kCoreVertexHeader = "#version 330 core\n"
                                          "#define attribute in\n"
                                          "#define varying out\n";
constexpr const char* kCoreFragmentHeader = "#version 330 core\n"
                                            "#define varying in\n"
                                            "#define texture2D texture\n"
                                            "out vec4 fragmentColour;\n";

// Appends text to the log, cut to its size, always ended by a 0 byte.
void appendLog(char* log, size_t logSize, size_t& used, std::string_view text)
{
    if (log == nullptr || logSize == 0)
    {
        return;
    }
    for (const char c : text)
    {
        if (used + 1 >= logSize)
        {
            break;
        }
        log[used++] = c;
    }
    log[used] = '\0';
}

GLuint compileShader(const Functions& gl, GLenum type, const char* header, const char* body, char* log, size_t logSize,
                     size_t& used)
{
    const GLuint shader = gl.createShader(type);
    if (shader == 0)
    {
        appendLog(log, logSize, used, "no shader object");
        return 0;
    }
    const GLchar* const sources[] = {header, body};
    gl.shaderSource(shader, 2, sources, nullptr);
    gl.compileShader(shader);
    GLint compiled = 0;
    gl.getShaderiv(shader, kCompileStatus, &compiled);
    if (compiled == 0)
    {
        appendLog(log, logSize, used, type == kVertexShader ? "the vertex shader: " : "the fragment shader: ");
        if (log != nullptr && used + 1 < logSize)
        {
            GLsizei length = 0;
            gl.getShaderInfoLog(shader, static_cast<GLsizei>(logSize - used), &length, log + used);
            used += static_cast<size_t>(length);
        }
        gl.deleteShader(shader);
        return 0;
    }
    return shader;
}
} // namespace

bool load(Functions& f, const char** missing)
{
    const bool all =
        loadOne(f.clearColor, "glClearColor", missing) && loadOne(f.clear, "glClear", missing) &&
        loadOne(f.viewport, "glViewport", missing) && loadOne(f.getString, "glGetString", missing) &&
        loadOne(f.getError, "glGetError", missing) && loadOne(f.pixelStorei, "glPixelStorei", missing) &&
        loadOne(f.readPixels, "glReadPixels", missing) && loadOne(f.drawArrays, "glDrawArrays", missing) &&
        loadOne(f.genTextures, "glGenTextures", missing) && loadOne(f.deleteTextures, "glDeleteTextures", missing) &&
        loadOne(f.bindTexture, "glBindTexture", missing) && loadOne(f.activeTexture, "glActiveTexture", missing) &&
        loadOne(f.texParameteri, "glTexParameteri", missing) && loadOne(f.texImage2D, "glTexImage2D", missing) &&
        loadOne(f.genBuffers, "glGenBuffers", missing) && loadOne(f.deleteBuffers, "glDeleteBuffers", missing) &&
        loadOne(f.bindBuffer, "glBindBuffer", missing) && loadOne(f.bufferData, "glBufferData", missing) &&
        loadOne(f.vertexAttribPointer, "glVertexAttribPointer", missing) &&
        loadOne(f.enableVertexAttribArray, "glEnableVertexAttribArray", missing) &&
        loadOne(f.createShader, "glCreateShader", missing) && loadOne(f.deleteShader, "glDeleteShader", missing) &&
        loadOne(f.shaderSource, "glShaderSource", missing) && loadOne(f.compileShader, "glCompileShader", missing) &&
        loadOne(f.getShaderiv, "glGetShaderiv", missing) &&
        loadOne(f.getShaderInfoLog, "glGetShaderInfoLog", missing) &&
        loadOne(f.createProgram, "glCreateProgram", missing) && loadOne(f.deleteProgram, "glDeleteProgram", missing) &&
        loadOne(f.attachShader, "glAttachShader", missing) &&
        loadOne(f.bindAttribLocation, "glBindAttribLocation", missing) &&
        loadOne(f.linkProgram, "glLinkProgram", missing) && loadOne(f.getProgramiv, "glGetProgramiv", missing) &&
        loadOne(f.getProgramInfoLog, "glGetProgramInfoLog", missing) &&
        loadOne(f.useProgram, "glUseProgram", missing) &&
        loadOne(f.getUniformLocation, "glGetUniformLocation", missing) &&
        loadOne(f.uniform1i, "glUniform1i", missing) && loadOne(f.genFramebuffers, "glGenFramebuffers", missing) &&
        loadOne(f.deleteFramebuffers, "glDeleteFramebuffers", missing) &&
        loadOne(f.bindFramebuffer, "glBindFramebuffer", missing) &&
        loadOne(f.framebufferTexture2D, "glFramebufferTexture2D", missing) &&
        loadOne(f.checkFramebufferStatus, "glCheckFramebufferStatus", missing);
    if (!all)
    {
        return false;
    }

    f.es = std::string_view(contextString(f, kVersion)).substr(0, 9) == "OpenGL ES";
    f.singleChannelFormat = f.es ? kLuminance : kRed;
    if (!f.es)
    {
        // The core profile draws nothing without a vertex array bound; OpenGL ES 2.0 has none and needs none.
        if (!loadOne(f.genVertexArrays, "glGenVertexArrays", missing) ||
            !loadOne(f.bindVertexArray, "glBindVertexArray", missing))
        {
            return false;
        }
        GLuint vertexArray = 0;
        f.genVertexArrays(1, &vertexArray);
        f.bindVertexArray(vertexArray);
    }
    return true;
}

const char* contextString(const Functions& functions, GLenum name)
{
    const GLubyte* text = functions.getString != nullptr ? functions.getString(name) : nullptr;
    return text != nullptr ? reinterpret_cast<const char*>(text) : "";
}

GLuint makeProgram(const Functions& gl, const char* vertexShader, const char* fragmentShader,
                   const char* const* attributes, size_t attributeCount, char* log, size_t logSize)
{
    size_t used = 0;
    appendLog(log, logSize, used, "");
    const GLuint vertex =
        compileShader(gl, kVertexShader, gl.es ? kEsVertexHeader : kCoreVertexHeader, vertexShader, log, logSize, used);
    if (vertex == 0)
    {
        return 0;
    }
    const GLuint fragment = compileShader(gl, kFragmentShader, gl.es ? kEsFragmentHeader : kCoreFragmentHeader,
                                          fragmentShader, log, logSize, used);
    if (fragment == 0)
    {
        gl.deleteShader(vertex);
        return 0;
    }
    const GLuint program = gl.createProgram();
    gl.attachShader(program, vertex);
    gl.attachShader(program, fragment);
    for (size_t i = 0; i < attributeCount; ++i)
    {
        gl.bindAttribLocation(program, static_cast<GLuint>(i), attributes[i]);
    }
    gl.linkProgram(program);
    // The shaders stay with the program until it is deleted.
    gl.deleteShader(vertex);
    gl.deleteShader(fragment);
    GLint linked = 0;
    gl.getProgramiv(program, kLinkStatus, &linked);
    if (linked == 0)
    {
        appendLog(log, logSize, used, "the program: ");
        if (log != nullptr && used + 1 < logSize)
        {
            GLsizei length = 0;
            gl.getProgramInfoLog(program, static_cast<GLsizei>(logSize - used), &length, log + used);
        }
        gl.deleteProgram(program);
        return 0;
    }
    return program;
}

} // namespace reborn::render::gl
