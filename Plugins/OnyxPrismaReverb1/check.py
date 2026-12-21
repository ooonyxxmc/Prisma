import ctypes as c
lib=c.CDLL('./linux/OnyxPrismaReverb1.so')
lib.ModuleEntry.argtypes=[c.c_void_p]
assert lib.ModuleEntry(lib._handle)
lib.GetPluginFactory.restype=c.c_void_p
f=lib.GetPluginFactory()
vt=c.cast(f,c.POINTER(c.POINTER(c.c_void_p)))[0]
n=c.CFUNCTYPE(c.c_int,c.c_void_p)(vt[4])(f)
assert n>=2
for k in range(n):
 buf=c.create_string_buffer(512)
 assert c.CFUNCTYPE(c.c_int,c.c_void_p,c.c_int,c.c_void_p)(vt[5])(f,k,buf)==0
 print(buf.raw[20:52].split(b'\0')[0],buf.raw[52:116].split(b'\0')[0])
c.CFUNCTYPE(c.c_int,c.c_void_p)(vt[2])(f)
lib.ModuleExit()
