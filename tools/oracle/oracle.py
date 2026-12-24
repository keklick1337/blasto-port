"""Python interface of the oracle: runs the original BLASTO.EXE and calls its functions. See docs/ORACLE.md.

    from oracle import Oracle
    o = Oracle()
    o.load(".tmp/reference/SPORT1/start.snap")
    print(o.call("rsin", 512))
    v = o.alloc(12); o.write_words(v, [100, 200, 300])
    print(o.call(0x80041B8C, v, o.player + 0x1F4))

The library is searched in $BLASTO_ORACLE_LIB, then in .tmp/build-oracle and build directories of the checkout; the disc
image in $BLASTO_DISC, then beside the decompilation's checkout.
"""

import contextlib
import ctypes as C
import json
import os
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOOK = C.CFUNCTYPE(C.c_int, C.c_void_p)


class OracleError(Exception):
    """A fault of the interpreted program (with its backtrace) or a wrong use of the interface."""


def _find_library():
    name = {"nt": "blasto_oracle.dll"}.get(os.name, "libblasto_oracle.so")
    candidates = [os.environ.get("BLASTO_ORACLE_LIB")]
    candidates += [ROOT / ".tmp/build-oracle" / name]
    candidates += sorted(ROOT.glob(f".tmp/build*/**/{name}")) + sorted(ROOT.glob(f"build*/**/{name}"))
    for c in candidates:
        if c and pathlib.Path(c).exists():
            return str(c)
    raise OracleError("libblasto_oracle is not built: cmake -S tools/oracle -B .tmp/build-oracle && ninja -C .tmp/build-oracle")


def find_disc():
    for c in (os.environ.get("BLASTO_DISC"), ROOT / ".tmp/Blasto.cue", ROOT.parent / "blasto-decomp/disks/Blasto/Blasto.cue"):
        if c and pathlib.Path(c).exists():
            return str(c)
    raise OracleError("no disc image: set BLASTO_DISC")


_lib = None


def _library():
    global _lib
    if _lib:
        return _lib
    lib = C.CDLL(_find_library())
    p, u, i, s = C.c_void_p, C.c_uint32, C.c_int, C.c_char_p
    for name, result, args in (
        ("create", p, (s, i, i, i)), ("destroy", None, (p,)), ("error", s, ()), ("boot", i, (p, s)),
        ("start_level", i, (p, i, s)), ("level_id", i, (s,)), ("level_name", s, (i,)), ("run", i, (p, u)),
        ("ticks", u, (p,)), ("exe", s, (p,)), ("game", u, (p,)), ("input", None, (p, C.c_uint16, i, i, i, i)), ("input_script", i, (p, s)),
        ("read", i, (p, u, p, u)), ("write", i, (p, u, p, u)), ("alloc", u, (p, u)), ("alloc_reset", None, (p,)),
        ("call", i, (p, u, C.POINTER(u), i, C.POINTER(u), C.POINTER(u))), ("hook_add", i, (p, u, HOOK, p)),
        ("hook_remove", None, (p, i)), ("arg", u, (p, i)), ("result", None, (p, u)), ("stop", None, (p,)),
        ("registers", C.POINTER(u), (p,)), ("gte", u, (p, i, i)), ("gte_set", None, (p, i, i, u)),
        ("gte_command", None, (p, u)), ("save", i, (p, s)), ("load", i, (p, s)), ("mark", i, (p, i)),
        ("rewind", i, (p, i)), ("address", u, (p, s)), ("relocate", u, (p, u)), ("name", s, (p, u)),
        ("backtrace", s, (p,)), ("trace", s, (p,)), ("trace_full", None, (p, i)), ("fields", s, (p, s, u)), ("field_list", s, ()), ("picture", i, (p, s, i)), ("vram", C.POINTER(C.c_uint16), (p,)),
    ):  # fmt: skip
        f = getattr(lib, "oracle_" + name)
        f.restype, f.argtypes = result, args
    _lib = lib
    return lib


def s32(v):
    """The value as a signed 32-bit integer."""
    return (v & 0xFFFFFFFF) - ((v & 0x80000000) << 1)


def level_id(name):
    return _library().oracle_level_id(str(name).encode())


def levels():
    """{number: name} of the levels that exist."""
    names = {i: _library().oracle_level_name(i) for i in range(50)}
    return {i: n.decode() for i, n in names.items() if n}


class View:
    """A structure of the running program with the field names of src/game/state/fields.def:

        p = o.actor(o.player); p.pos; p.health = 6000; p.vel = (0, -100, 0); p.all()["anim_id"]
    """

    _layouts = {}

    def __init__(self, oracle, structure, address):
        if not self._layouts:
            for s, name, kind, offset, count in json.loads(_library().oracle_field_list().decode()):
                if offset >= 0 and 1 <= kind <= 7:
                    n = 3 if kind in (5, 6) else count
                    self._layouts.setdefault(s, {})[name] = (offset, f"{n}{' ihHBihI'[kind]}", n)  # enum FieldType
        self.__dict__.update(_o=oracle, _s=structure, address=address, _layout=self._layouts[structure])

    def __getattr__(self, name):
        if name not in self._layout:
            raise AttributeError(f"{self._s} has no field {name}")
        offset, fmt, n = self._layout[name]
        v = self._o.unpack(self.address + offset, fmt)
        return v if n > 1 else v[0]

    def __setattr__(self, name, value):
        offset, fmt, n = self._layout[name]
        self._o.pack(self.address + offset, fmt, *(value if n > 1 else (value,)))

    def all(self):
        return json.loads(self._o._lib.oracle_fields(self._o._m, self._s.encode(), self.address).decode())


class Oracle:
    """A machine. Create one per process or thread; machines do not share anything."""

    def __init__(self, disc=None, draw=False, analog=False, verbose=False):
        self._lib = _library()
        self._failure = None
        self._m = self._lib.oracle_create((disc or find_disc()).encode(), draw, analog, verbose)
        if not self._m:
            raise OracleError(self._lib.oracle_error().decode())
        self._hooks = {}

    def close(self):
        if self._m:
            self._lib.oracle_destroy(self._m)
            self._m = None

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def __del__(self):
        with contextlib.suppress(Exception):
            self.close()

    def _check(self, r):
        failure, self._failure = self._failure, None
        if failure:
            raise failure
        if r < 0:
            raise OracleError(self._lib.oracle_error().decode())
        return r

    # Programs, snapshots and time.

    def start_level(self, level, exe="BLASTO"):
        """Start the game at a level (name or number); run() then plays it."""
        self._check(self._lib.oracle_start_level(self._m, level if isinstance(level, int) else level_id(level), exe.encode()))

    def boot(self, exe):
        self._check(self._lib.oracle_boot(self._m, exe.encode()))

    def run(self, ticks=1):
        """Run ticks (30 per second). Returns "done", "stopped" (a hook called stop()) or "ended"."""
        return ("done", "stopped", "ended")[self._check(self._lib.oracle_run(self._m, ticks))]

    @property
    def ticks(self):
        return self._lib.oracle_ticks(self._m)

    def load(self, path):
        self._check(self._lib.oracle_load(self._m, str(path).encode()))

    def save(self, path):
        self._check(self._lib.oracle_save(self._m, str(path).encode()))

    def mark(self, slot=0):
        """Remember the whole machine in memory; rewind() goes back to it (about a millisecond)."""
        self._check(self._lib.oracle_mark(self._m, slot))

    def rewind(self, slot=0):
        self._check(self._lib.oracle_rewind(self._m, slot))

    def input(self, buttons=0, lx=128, ly=128, rx=128, ry=128):
        self._lib.oracle_input(self._m, buttons, lx, ly, rx, ry)

    def input_script(self, text):
        self._check(self._lib.oracle_input_script(self._m, text.encode()))

    # Memory. Addresses are those of the program that runs.

    def read(self, address, size):
        buffer = C.create_string_buffer(size)
        self._check(self._lib.oracle_read(self._m, address, buffer, size))
        return buffer.raw

    def write(self, address, data):
        self._check(self._lib.oracle_write(self._m, address, bytes(data), len(data)))

    def unpack(self, address, fmt):
        """struct.unpack at an address, little endian: o.unpack(p + 0x1F4, "3i")."""
        fmt = "<" + fmt
        return struct.unpack(fmt, self.read(address, struct.calcsize(fmt)))

    def pack(self, address, fmt, *values):
        self.write(address, struct.pack("<" + fmt, *values))

    def u32(self, a):
        return self.unpack(a, "I")[0]

    def s32(self, a):
        return self.unpack(a, "i")[0]

    def u16(self, a):
        return self.unpack(a, "H")[0]

    def s16(self, a):
        return self.unpack(a, "h")[0]

    def u8(self, a):
        return self.read(a, 1)[0]

    def string(self, a, limit=256):
        return self.read(a, limit).split(b"\0")[0].decode("latin1")

    def write_words(self, address, values):
        self.write(address, b"".join(struct.pack("<I", v & 0xFFFFFFFF) for v in values))

    def alloc(self, size):
        """Zeroed memory for structures of a test (48 KB in all, freed by alloc_reset() and by loading a snapshot)."""
        a = self._lib.oracle_alloc(self._m, size)
        if not a:
            raise OracleError(self._lib.oracle_error().decode())
        return a

    def alloc_reset(self):
        self._lib.oracle_alloc_reset(self._m)

    # Calls and hooks.

    def address(self, f):
        """Address of "func_80041B8C", of a library function's name, or of an address of BLASTO.EXE (BABES is shifted)."""
        if isinstance(f, int):
            return self._lib.oracle_relocate(self._m, f)
        a = self._lib.oracle_address(self._m, f.encode())
        if not a:
            raise OracleError(f"unknown function {f}")
        return self._lib.oracle_relocate(self._m, a) if f.startswith(("func_", "D_")) else a

    def call(self, function, *args):
        """Call a function; returns v0 as a signed integer. Bytes and strings are copied to test memory first."""
        values = []
        for a in args:
            if isinstance(a, str):
                a = a.encode("latin1") + b"\0"
            if isinstance(a, (bytes, bytearray)):
                p = self.alloc(len(a))
                self.write(p, a)
                a = p
            values.append(a & 0xFFFFFFFF)
        v0 = C.c_uint32()
        self._check(self._lib.oracle_call(self._m, self.address(function), (C.c_uint32 * len(values))(*values), len(values), C.byref(v0), None))
        return s32(v0.value)

    def on_call(self, function, handler):
        """handler(o) runs whenever the function is entered. If it returns a number, that is the function's result and
        the function itself does not run; None lets it run."""

        def entry(_):
            try:
                r = handler(self)
            except BaseException as e:  # ctypes would only print it: stop, and raise it from run() or call()
                self._failure = self._failure or e
                self._lib.oracle_stop(self._m)
                return 0
            if r is None:
                return 0
            self._lib.oracle_result(self._m, int(r) & 0xFFFFFFFF)
            return 1

        hook = HOOK(entry)
        i = self._lib.oracle_hook_add(self._m, self.address(function), hook, None)
        self._hooks[i] = hook
        return i

    def remove_hook(self, i):
        self._lib.oracle_hook_remove(self._m, i)
        self._hooks.pop(i, None)

    @contextlib.contextmanager
    def calls(self, function, nargs=4):
        """with o.calls("rand", 0) as c: ... -> c is the list of the argument tuples of every call."""
        seen = []
        i = self.on_call(function, lambda o: seen.append(tuple(o.arg(k) for k in range(nargs))))
        try:
            yield seen
        finally:
            self.remove_hook(i)

    def arg(self, i):
        return s32(self._lib.oracle_arg(self._m, i))

    def stop(self):
        self._lib.oracle_stop(self._m)

    @property
    def registers(self):
        return self._lib.oracle_registers(self._m)

    def name(self, address):
        return self._lib.oracle_name(self._m, address).decode()

    def backtrace(self):
        return self._lib.oracle_backtrace(self._m).decode()

    # The geometry coprocessor.

    def gte(self, index, control=False):
        return self._lib.oracle_gte(self._m, control, index)

    def gte_set(self, index, value, control=False):
        self._lib.oracle_gte_set(self._m, control, index, value & 0xFFFFFFFF)

    def gte_command(self, command):
        self._lib.oracle_gte_command(self._m, command)

    # The game.

    @property
    def game(self):
        """Address of the game structure (*D_800CDC9C); 0 before it exists and in the front end."""
        return self._lib.oracle_game(self._m)

    @property
    def exe(self):
        """The program that runs now: "BLASTO", "BABES", "FRONTEND", "SCUS_944.12"."""
        return self._lib.oracle_exe(self._m).decode()

    @property
    def player(self):
        return self.u32(self.game + 0x54) if self.game else 0

    def actors(self):
        """Addresses of all actors, in list order."""
        out, a = [], self.u32(self.game + 0x48) if self.game else 0
        while a:
            out.append(a)
            a = self.u32(a + 0x1C)
        return out

    def actor(self, address):
        return View(self, "Actor", address)

    def view(self, structure, address):
        """View of a "GameState", "PlayerState" (both at `game`), "LevelInstance", "Model", "Group", "TaggedObject"."""
        return View(self, structure, address)

    def trace(self):
        """The state as in the trace files, as a dictionary."""
        return json.loads(self.trace_line())

    def trace_line(self, full=False):
        """The line of the trace file itself; with every known field of every actor when `full`."""
        self._lib.oracle_trace_full(self._m, full)
        return self._lib.oracle_trace(self._m).decode()

    def picture(self, path, displayed=False):
        """Save the last picture as PNG (needs draw=True)."""
        self._check(self._lib.oracle_picture(self._m, str(path).encode(), displayed))
