"""Pass a library path. With no port argument this only checks the ABI."""
import ctypes as c
import sys

class Config(c.Structure):
    _fields_ = [('speedLimit', c.c_double), ('tolerance', c.c_double),
                ('baud', c.c_int), ('motorId', c.c_int), ('speedRamp', c.c_int)]

class Status(c.Structure):
    _fields_ = [('angle', c.c_double)] + [
        (k, c.c_int) for k in 'station temperature fault running lastResult'.split()]

def load(path):
    lib = c.CDLL(path)
    I, D, S = c.c_int, c.c_double, c.c_char_p
    signatures = dict(Enumerate=[S,I], Open=[S,I,I], Close=[], IsConnected=[],
        MoveTo=[I,I], RunSequence=[I,I,I], Stop=[], SetHome=[], GoHome=[I], Jog=[I,D], SetSpeed=[D],
        SetSpeedRamp=[I], SetTolerance=[D], GetConfig=[c.POINTER(Config)],
        GetStatus=[c.POINTER(Status)], SetLogEnabled=[I])
    for name, args in signatures.items():
        fn = getattr(lib, 'Wheel_' + name)
        fn.argtypes = args
        fn.restype = I
    return lib

if __name__ == '__main__':
    w = load(sys.argv[1])
    def check(code):
        if code < 0:
            raise RuntimeError("Wheel SDK error %d" % code)
    assert c.sizeof(Status) == 32
    state = Status()
    assert w.Wheel_GetStatus(c.byref(state)) == -2 and state.running == state.lastResult == 0
    config = Config()
    check(w.Wheel_GetConfig(c.byref(config)))
    assert config.speedRamp == 0 and w.Wheel_SetSpeedRamp(1) == -2
    assert (config.speedLimit, config.tolerance, config.baud, config.motorId) == (6000, 1, 921600, 1)
    check(w.Wheel_SetLogEnabled(0))
    if len(sys.argv) > 2:
        check(w.Wheel_Open(sys.argv[2].encode(), 921600, 1))
        try:
            if input('Wheel physically at station 1? Type HOME to calibrate: ') == 'HOME':
                check(w.Wheel_SetHome())
                target = int(input('Move to station (1-6): '))
                check(w.Wheel_MoveTo(target, 1))
                state = Status()
                check(w.Wheel_GetStatus(c.byref(state)))
                print(state.station, state.angle, state.fault)
        finally:
            check(w.Wheel_Close())
