# prints the load bases of PG_STG1..3 from a Wine state dump (dump_N.bin): g_pgStgModules (0x535fd0) holds the HMODULEs = bases
import struct,sys
d=open(sys.argv[1],"rb").read()
base,size=struct.unpack_from("<II",d,8); data=d[16:16+size]
print(",".join(hex(struct.unpack_from("<I",data,0x535fd0+4*i-base)[0]) for i in range(3)))
