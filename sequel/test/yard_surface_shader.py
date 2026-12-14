"""Execute shader regressions for yard_surface_motion.js; no third-party Python packages."""
import ctypes as C
import json
import math
import os
import sys

os.environ.setdefault('EGL_PLATFORM', 'surfaceless')
egl = C.CDLL('libEGL.so.1')
gl = C.CDLL('libGLESv2.so.2')
P, I, U, F = C.c_void_p, C.c_int, C.c_uint, C.c_float


def api(lib, name, result, *args):
    method = getattr(lib, name)
    method.restype, method.argtypes = result, args
    return method


def ints(*values):
    return (I * len(values))(*values)


api(egl, 'eglGetDisplay', P, P)
api(egl, 'eglInitialize', U, P, P, P)
api(egl, 'eglBindAPI', U, U)
api(egl, 'eglChooseConfig', U, P, P, P, I, P)
api(egl, 'eglCreatePbufferSurface', P, P, P, P)
api(egl, 'eglCreateContext', P, P, P, P, P)
api(egl, 'eglMakeCurrent', U, P, P, P, P)
display = egl.eglGetDisplay(None)
assert egl.eglInitialize(display, None, None), 'EGL initialization failed'
assert egl.eglBindAPI(0x30A0)
config, count = P(), I()
assert egl.eglChooseConfig(display, ints(0x3033, 1, 0x3040, 64, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3038), C.byref(config), 1, C.byref(count)) and count.value
surface = egl.eglCreatePbufferSurface(display, config, ints(0x3057, 1, 0x3056, 1, 0x3038))
context = egl.eglCreateContext(display, config, None, ints(0x3098, 3, 0x3038))
assert egl.eglMakeCurrent(display, surface, surface, context)
api(gl, 'glGetString', C.c_char_p, U)
print('Shader driver:', gl.glGetString(0x1F02).decode(), '/', gl.glGetString(0x1F01).decode())
for name, result, args in [
    ('glCreateShader', U, [U]), ('glShaderSource', None, [U, I, P, P]),
    ('glCompileShader', None, [U]), ('glGetShaderiv', None, [U, U, P]),
    ('glGetShaderInfoLog', None, [U, I, P, P]), ('glCreateProgram', U, []),
    ('glAttachShader', None, [U, U]), ('glTransformFeedbackVaryings', None, [U, I, P, U]),
    ('glLinkProgram', None, [U]), ('glGetProgramiv', None, [U, U, P]),
    ('glGetProgramInfoLog', None, [U, I, P, P]), ('glUseProgram', None, [U]),
    ('glGetUniformLocation', I, [U, C.c_char_p]), ('glUniform1f', None, [I, F]),
    ('glUniform1i', None, [I, I]), ('glUniform2f', None, [I, F, F]),
    ('glUniform3f', None, [I, F, F, F]), ('glVertexAttrib2f', None, [U, F, F]),
    ('glVertexAttrib3f', None, [U, F, F, F]), ('glVertexAttrib4f', None, [U, F, F, F, F]),
    ('glGenBuffers', None, [I, P]), ('glBindBuffer', None, [U, U]),
    ('glBufferData', None, [U, C.c_ssize_t, P, U]), ('glBindBufferBase', None, [U, U, U]),
    ('glEnable', None, [U]), ('glDisable', None, [U]), ('glBeginTransformFeedback', None, [U]),
    ('glDrawArrays', None, [U, I, I]), ('glEndTransformFeedback', None, []),
    ('glMapBufferRange', P, [U, C.c_ssize_t, C.c_ssize_t, U]), ('glUnmapBuffer', U, [U]),
    ('glViewport', None, [I, I, I, I]), ('glReadPixels', None, [I, I, I, I, U, U, P]),
    ('glGenTextures', None, [I, P]), ('glBindTexture', None, [U, U]),
    ('glTexStorage3D', None, [U, I, U, I, I, I]), ('glActiveTexture', None, [U]),
    ('glGetError', U, []),
]:
    api(gl, name, result, *args)


def build(vertex, fragment, varyings=()):
    program = gl.glCreateProgram()
    for kind, source in [(0x8B31, vertex), (0x8B30, fragment)]:
        shader = gl.glCreateShader(kind)
        text = C.c_char_p(source.encode())
        gl.glShaderSource(shader, 1, C.byref(text), None)
        gl.glCompileShader(shader)
        ok = I()
        gl.glGetShaderiv(shader, 0x8B81, C.byref(ok))
        if not ok.value:
            log = C.create_string_buffer(8192)
            gl.glGetShaderInfoLog(shader, 8192, None, log)
            raise AssertionError(log.value.decode())
        gl.glAttachShader(program, shader)
    if varyings:
        names = (C.c_char_p * len(varyings))(*(name.encode() for name in varyings))
        gl.glTransformFeedbackVaryings(program, len(varyings), names, 0x8C8C)
    gl.glLinkProgram(program)
    ok = I()
    gl.glGetProgramiv(program, 0x8B82, C.byref(ok))
    if not ok.value:
        log = C.create_string_buffer(8192)
        gl.glGetProgramInfoLog(program, 8192, None, log)
        raise AssertionError(log.value.decode())
    return program


def uniform(program, name, values, integer=False):
    location = gl.glGetUniformLocation(program, name.encode())
    method = gl.glUniform1i if integer else getattr(gl, f'glUniform{len(values)}f')
    method(location, *values)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def norm(a):
    return [x / math.sqrt(dot(a, a)) for x in a]


def sub(a, b):
    return [x - y for x, y in zip(a, b)]


def smooth(a, b, x):
    t = max(0, min(1, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def rotate(vector, angles):
    x, y, z = vector
    roll, pitch = angles
    x, y = math.cos(roll) * x - math.sin(roll) * y, math.sin(roll) * x + math.cos(roll) * y
    y, z = math.cos(pitch) * y - math.sin(pitch) * z, math.sin(pitch) * y + math.cos(pitch) * z
    return [x, y, z]


data = json.load(sys.stdin)
failures = data.get('extraFailures', [])
tf = build(data['vertex'], '#version 300 es\nprecision highp float; out vec4 pixel; void main(){pixel=vec4(0.);}', ['uv', 'normal', 'tangent', 'bitangent', 'pos'])
buffer = U()
gl.glGenBuffers(1, C.byref(buffer))
gl.glBindBuffer(0x8C8E, buffer)
gl.glBufferData(0x8C8E, 14 * 4, None, 0x88E9)
gl.glBindBufferBase(0x8C8E, 0, buffer)


def vertex(attributes, corner, face):
    gl.glUseProgram(tf)
    for name, values in {'eye': [0, 0, -10], 'right': [1, 0, 0], 'up': [0, 1, 0], 'look': [0, 0, 1], 'lens': [1, 1], 'mirror': [1]}.items():
        uniform(tf, name, values)
    for location, values in {'0': corner, '1': face, **attributes}.items():
        getattr(gl, f'glVertexAttrib{len(values)}f')(int(location), *values)
    if '6' not in attributes:
        gl.glVertexAttrib3f(6, 0, 0, 0)
    gl.glEnable(0x8C89)
    gl.glBeginTransformFeedback(0)
    gl.glDrawArrays(0, 0, 1)
    gl.glEndTransformFeedback()
    gl.glDisable(0x8C89)
    pointer = gl.glMapBufferRange(0x8C8E, 0, 14 * 4, 1)
    assert pointer, 'Could not read transform feedback'
    result = list((F * 14).from_address(pointer))
    gl.glUnmapBuffer(0x8C8E)
    return result


for case in data['cases']:
    worst = {name: 0 for name in case['states'] if name != 'fixed'}
    absolute_error = 0
    for face_axis in range(3):
        for sign in [-1, 1]:
            face = [0, 0, 0]
            face[face_axis] = sign
            corner = [.23, -.17, .31]
            corner[face_axis] = sign * .5
            reference = vertex(case['states']['fixed'], corner, face)
            tangent_axis = [1, 0, 0] if face[1] else [-face[2], 0, face[0]]
            bitangent_axis = [0, 0, 1] if face[1] else [0, -1, 0]
            point = [c * extent + origin for c, extent, origin in zip(corner, case['states']['fixed']['3'], case['origin'])]
            layer = case['states']['fixed']['4'][3] % 32
            scale = 1.25 if layer == 30 else .625 if layer == 31 else .5
            wanted_uv = [dot(point, axis) * scale for axis in [tangent_axis, bitangent_axis]]
            absolute_error = max(absolute_error, max(abs(x - y) for x, y in zip(reference[:2], wanted_uv)))
            for name in worst:
                observed = vertex(case['states'][name], corner, face)
                worst[name] = max(worst[name], max(abs(x - y) for x, y in zip(reference[:2], observed[:2])))
                normal, tangent, bitangent = observed[2:5], observed[5:8], observed[8:11]
                if max(abs(dot(a, b)) for a, b in [(normal, tangent), (normal, bitangent), (tangent, bitangent)]) > 2e-5:
                    failures.append(f'{case["name"]}/{name}: shading axes are not orthogonal')
                for start, axis in [(2, face), (5, tangent_axis), (8, bitangent_axis)]:
                    wanted_axis = rotate(axis, case['states'][name]['5'])
                    if max(abs(a - b) for a, b in zip(wanted_axis, observed[start:start + 3])) > 2e-5:
                        failures.append(f'{case["name"]}/{name}: shading axis {start} did not follow the rigid rotation')
    print(f'{case["name"]}: maximum absolute metric UV error {absolute_error:.8f}')
    if absolute_error > 2e-5:
        failures.append(f'{case["name"]}: absolute metric UVs differ from the surface coordinates by {absolute_error:.8f}')
    for name, error in worst.items():
        print(f'{case["name"]}/{name}: maximum material-point UV drift {error:.8f}')
        if error > 2e-5:
            failures.append(f'{case["name"]}/{name}: UV moved by {error:.8f} at the same material point')
    fixed = case['states']['fixed']['4']
    for name in worst:
        observed = case['states'][name]['4']
        if abs((fixed[3] % 32) - (observed[3] % 32)) > 1e-5 or max(abs(x - y) for x, y in zip(fixed[:3], observed[:3])) > 1e-5:
            failures.append(f'{case["name"]}/{name}: release changes material layer or tint ({fixed} -> {observed})')

# Use the production fragment shader on a one-pixel surface with known data.
# The reference evaluates its material model using the virtual mirror eye
# and the unchanged real lamp, which are independently selectable here.
probe_vertex = '''#version 300 es
precision highp float;
uniform vec3 probePos,probeNormal;
out vec3 normal,pos,tint;
flat out vec3 tangent,bitangent;
out vec2 uv; flat out float layer;
void main(){
  pos=probePos;normal=probeNormal;tint=vec3(.25,.29,.31);
  tangent=vec3(1.,0.,0.);bitangent=vec3(0.,-1.,0.);uv=vec2(.5);layer=30.;
  gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0.,1.);
}'''
fragment = build(probe_vertex, data['fragment'])
gl.glUseProgram(fragment)
texture = U()
gl.glGenTextures(1, C.byref(texture))
gl.glActiveTexture(0x84C0)
gl.glBindTexture(0x8C1A, texture)
gl.glTexStorage3D(0x8C1A, 1, 0x8058, 1, 1, 1)
for name, values in {'flash': [0], 'relief': [0], 'flashPoint': [0, 0, 0]}.items():
    uniform(fragment, name, values)
for name in ['tiles', 'normals', 'dawn']:
    uniform(fragment, name, [0], True)
gl.glViewport(0, 0, 1, 1)


def expected(eye, point, normal, mirror, physical_lamp=True):
    offset = sub([eye[0], eye[1] * mirror, eye[2]], point)
    distance = math.sqrt(dot(offset, offset))
    view = norm(offset)
    reflected = [2 * dot(view, normal) * n - v for n, v in zip(normal, view)]
    key = norm([-.62, .71, -.33])
    lit = max(0, dot(normal, key))
    base = [.25, .29, .31]
    color = [b * (a + lit * k) for b, a, k in zip(base, [.44, .49, .64], [.59, .46, .34])]
    lamp_eye = eye if physical_lamp else [eye[0], eye[1] * mirror, eye[2]]
    lamp_delta = [e - p + d for e, p, d in zip(lamp_eye, point, [-1.7, 1.8, -.65])]
    light = norm(lamp_delta)
    diffuse = max(0, dot(normal, light)) / (1 + .095 * dot(lamp_delta, lamp_delta))
    glint = max(0, dot(reflected, key)) ** 32 * lit + max(0, dot(reflected, light)) ** 32 * diffuse
    horizon = max(0, min(1, .5 + .5 * reflected[1]))
    color = [c + b * k * diffuse + .68 * (glint * spec + .18 * horizon * env)
             for c, b, k, spec, env in zip(color, base, [.52, .40, .26], [1, .86, .64], [.58, .78, 1])]
    fog = smooth(12, 105, distance) * .94
    height = smooth(0, 58, point[1])
    haze = [a * (1 - height) + b * height for a, b in zip([.88, .46, .45], [.42, .36, .60])]
    return [max(0, min(1, c * (1 - fog) + h * fog)) for c, h in zip(color, haze)]


lamp_separation = 0
for eye, point, normal in [
    ([0, 2, 0], [1, 1, 4], [0, 0, -1]),
    ([0, 2, 0], [1, 5, 2], [0, -1, 0]),
    ([0, 2, 0], [1, .5, 3], norm([.5, .4, -1])),
    ([0, 2, 0], [-1.7, 3, -.65], [0, -1, 0]),
]:
    for mirror in [1, -1]:
        for name, values in {'eye': eye, 'probePos': point, 'probeNormal': normal, 'mirror': [mirror]}.items():
            uniform(fragment, name, values)
        gl.glDrawArrays(4, 0, 3)
        rgba = (C.c_ubyte * 4)()
        gl.glReadPixels(0, 0, 1, 1, 0x1908, 0x1401, rgba)
        wanted = expected(eye, point, normal, mirror)
        error = max(abs(rgba[i] / 255 - wanted[i]) for i in range(3))
        print(f'Lighting mirror={mirror}, point={point}: maximum channel error {error:.6f}')
        if error > 2 / 255:
            failures.append(f'Lighting mirror={mirror}, point={point}: virtual-eye/physical-lamp reference differs by {error:.6f}')
        alternate = expected(eye, point, normal, mirror, False)
        lamp_separation = max(lamp_separation, max(abs(a - b) for a, b in zip(wanted, alternate)))
assert lamp_separation > .025, 'Lighting samples do not distinguish an incorrectly mirrored lamp'
error = gl.glGetError()
assert not error, f'GLES error {hex(error)}'
if failures:
    print('\n'.join('FAIL: ' + failure for failure in failures), file=sys.stderr)
    sys.exit(1)
print('Production packing, six-face UV continuity, release materials and reflected lighting passed.')
