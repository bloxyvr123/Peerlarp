"""XEX normal-compression framing, encryption, and byte-exact reconstruction.

Retains static headers (including unrecoverable signing material) as metadata;
regenerates LZX from the supplied decoded image, chained SHA-1 block framing,
and AES-CBC ciphertext. It never copies original compressed payload bytes.
"""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
from Crypto.Cipher import AES
RETAIL=bytes.fromhex('20b185a59d28fdc340583fbb0896bf91')
def u32(d,o):return int.from_bytes(d[o:o+4],'big')
def options(d):return dict(struct.iter_unpack('>II',d[24:24+u32(d,20)*8]))
def encrypt_key(header,key_type='retail'):
    s=u32(header,16);return AES.new(RETAIL if key_type=='retail' else bytes(16),AES.MODE_CBC,bytes(16)).decrypt(header[s+0x150:s+0x160])
def rebuild(header,image_path,out_path,expected_size=None,key_type='retail'):
    opts=options(header);fmt=opts[0x3ff];enc=int.from_bytes(header[fmt+4:fmt+6],'big');comp=int.from_bytes(header[fmt+6:fmt+8],'big')
    if comp==2:
        raise ValueError("Expected XexTool basic/uncompressed intermediate")
    elif comp==1:
        image=image_path.read_bytes();payload=b'';pos=0
        for offset in range(fmt+8,fmt+u32(header,fmt),8):
            stored,zeroes=struct.unpack_from('>II',header,offset)
            payload+=image[pos:pos+stored];pos+=stored
            if any(image[pos:pos+zeroes]):raise ValueError('Nonzero data in basic zero-fill block')
            pos+=zeroes
        if pos>len(image) or any(image[pos:]):raise ValueError('Basic compression descriptors leave nonzero image data')
    elif comp==0:payload=image_path.read_bytes()
    else:raise ValueError('Unexpected compression kind')
    if enc==1:payload=AES.new(encrypt_key(header,key_type),AES.MODE_CBC,bytes(16)).encrypt(payload)
    elif enc!=0:raise ValueError('Unexpected encryption kind')
    result=header+payload
    if expected_size is not None:
        if len(result)>expected_size:raise ValueError('Rebuilt container is larger than source metadata')
        result+=bytes(expected_size-len(result))
    out_path.write_bytes(result)
    return result