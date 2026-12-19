from pathlib import Path
import re,struct,hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
AUDIT=[]
PEERSLOP_SETTINGS=False
INSTALLED_RUNTIME="PeerSlopRuntime.xex"
TOOL=None
def rewrite(value):
    if value=='PeerPressure/':return 'PeerSlop/'
    pairs=[
      (r'PeerPressure\DashLaunch\launch.xex',INSTALLED_RUNTIME),
      (r'PeerPressure\DashLaunch\lhelper.xex','lhelper.xex'),
      (r'PeerPressure\DashLaunch\settings.xex',r'DashLaunch\DashLaunch.xex'),
      (r'PPROOT:\System',r'Hdd:\PeerSlop'),
      (r'PPROOT:\OtherOS',r'PPROOT:\Xell'),
      (r'PeerPressure\System','PeerSlop'),
      (r'PeerPressure\OtherOS','Xell'),
      (r'PeerPressure\Themes',r'PeerSlop\Themes'),
      (r'PeerPressure\SideLoading',r'PeerSlop\SideLoading'),
      (r'game:\SoftmodData\System',r'game:\SoftmodData\PeerSlop'),
    ]
    for old,new in pairs:value=value.replace(old,new)
    # Exact root directory strings (not program names or archive namespace).
    for prefix in [r'\Device\Harddisk0\Partition1', 'Hdd1:', 'Hdd:', '0:']:
        if value==prefix+r'\PeerPressure':value=prefix if prefix.startswith('\\Device') else prefix+'\\'
    return value

def pe_info(b):
    p=struct.unpack_from('<I',b,60)[0];count=struct.unpack_from('<H',b,p+6)[0];opt=p+24
    base=struct.unpack_from('<I',b,opt+28)[0];size=struct.unpack_from('<H',b,p+20)[0];sections=[]
    for i in range(count):
        h=opt+size+i*40;vs,rva,rawsize,raw=struct.unpack_from('<4I',b,h+8);flags=struct.unpack_from('<I',b,h+36)[0]
        sections.append((raw,rawsize,rva,flags))
    return base,sections

def patch_strings(raw,tag,is_pe=False):
    data=bytearray(raw);changes=[]
    # Parse UTF16 first, so ASCII parsing does not interpret its final character.
    occupied=set()
    for encoding,pattern in [('utf-16-be',rb'(?:\x00[\x20-\x7e]){4,}\x00\x00'),('ascii',rb'[\x20-\x7e]{4,}\x00')]:
        unit=2 if encoding!='ascii' else 1
        for m in re.finditer(pattern,raw):
            if any(i in occupied for i in range(m.start(),m.end())):continue
            value=m[0][:-unit].decode(encoding)
            new=rewrite(value)
            if new==value:continue
            occupied.update(range(m.start(),m.end()))
            end=m.end()
            # Only consume terminator/alignment bytes, never another datum.
            while end<len(raw) and raw[end]==0 and end%4:end+=1
            changes.append({'start':m.start(),'end':end,'old':value,'new':new,'encoding':encoding,
                            'payload':new.encode(encoding)+bytes(unit)})
    if not changes:return raw
    # Most paths shrink and stay at exactly their existing addresses. For the
    # installer staging paths that grow, repack the changed string slots only.
    relocate=any(len(c['payload'])>c['end']-c['start'] for c in changes)
    base,sections=pe_info(raw) if is_pe else (0,[])
    def va(offset):
        for off,size,rva,flags in sections:
            if off<=offset<off+size:return base+rva+offset-off
        raise ValueError('String not in a PE section')
    moves={}
    if relocate:
        if not is_pe:raise ValueError('Raw path grew: '+tag)
        slots=[]
        for c in changes:
            data[c['start']:c['end']]=bytes(c['end']-c['start'])
            slots.append([c['start'],c['end']])
        # Merge adjacent changed slots; neither executable code nor unrelated
        # string/data bytes may be reused by this allocator.
        merged=[]
        for start,end in sorted(slots):
            if merged and start<=merged[-1][1]:merged[-1][1]=max(end,merged[-1][1])
            else:merged.append([start,end])
        for c in sorted(changes,key=lambda x:len(x['payload']),reverse=True):
            choices=[s for s in merged if s[1]-((s[0]+3)&~3)>=len(c['payload'])]
            if not choices:raise ValueError('Changed path slots cannot accommodate root layout: '+tag)
            slot=min(choices,key=lambda s:s[1]-s[0]);dest=(slot[0]+3)&~3;slot[0]=dest+len(c['payload'])
            data[dest:dest+len(c['payload'])]=c['payload'];c['destination']=dest
            old,new=va(c['start']),va(dest)
            if old!=new:
                if (old+0x8000)>>16!=(new+0x8000)>>16 or old>>16!=new>>16:
                    raise ValueError('Address high-half relocation required; refusing '+tag)
                moves[old]=new
        # Adjust data pointers and PPC low-half address references. Require
        # at least one reference for each moved string and record every edit.
        def register_value(pos, reg, floor, depth=0):
            if depth>8: return None
            for cursor in range(pos-4, max(floor-4,pos-1028), -4):
                w=struct.unpack_from('>I',raw,cursor)[0]
                op=w>>26;rt=(w>>21)&31;ra=(w>>16)&31;rb=(w>>11)&31
                immediate=w&0xffff
                signed=immediate-0x10000 if immediate&0x8000 else immediate
                if op==18 and w&1 and reg<=12: return None
                if op==15 and rt==reg:
                    if ra==0:return (signed<<16)&0xffffffff
                    parent=register_value(cursor,ra,floor,depth+1)
                    return None if parent is None else (parent+(signed<<16))&0xffffffff
                if op==14 and rt==reg:
                    parent=0 if ra==0 else register_value(cursor,ra,floor,depth+1)
                    return None if parent is None else (parent+signed)&0xffffffff
                if op==24 and ra==reg:
                    parent=register_value(cursor,rt,floor,depth+1)
                    return None if parent is None else parent|immediate
                if op==31 and ((w>>1)&1023)==444 and ra==reg:
                    return register_value(cursor,rt,floor,depth+1) if rt==rb else None
                if op in (32,33,34,35,40,41,42,43,46) and rt==reg:return None
            return None
        refs={old:[] for old in moves}
        for off,size,rva,flags in sections:
            if flags&0x20000000:
                for pos in range(off,off+size-3,4):
                    word=struct.unpack_from('>I',raw,pos)[0];opcode=word>>26;low=word&0xffff
                    for old,new in moves.items():
                        if low!=(old&0xffff):continue
                        # addi with a nonzero base, or ori address construction.
                        if opcode==14 and ((word>>16)&31)!=0:
                            parent=register_value(pos,(word>>16)&31,off)
                            signed=low-0x10000 if low&0x8000 else low
                            resolved=None if parent is None else (parent+signed)&0xffffffff
                        elif opcode==24:
                            parent=register_value(pos,(word>>21)&31,off)
                            resolved=None if parent is None else parent|low
                        else: continue
                        # An equal low half is insufficient: GPU/MMIO constants
                        # such as C0006100 coexist with the 82006100 string.
                        if resolved==old:
                            struct.pack_into('>I',data,pos,(word&0xffff0000)|(new&0xffff));refs[old].append(hex(pos))
            else:
                for pos in range(off,off+size-3,4):
                    if any(c['start']<=pos<c['end'] for c in changes):continue
                    old=struct.unpack_from('>I',raw,pos)[0]
                    if old in moves:struct.pack_into('>I',data,pos,moves[old]);refs[old].append(hex(pos))
        for old,sites in refs.items():
            if not sites:raise ValueError('No references found for moved path '+hex(old)+' in '+tag)
        AUDIT.append(dict(file=tag,address_relocations={hex(old):dict(new=hex(new),references=refs[old]) for old,new in moves.items()}))
    else:
        for c in changes:
            data[c['start']:c['end']]=c['payload']+bytes(c['end']-c['start']-len(c['payload']))
            c['destination']=c['start']
    assert len(data)==len(raw)
    AUDIT.append(dict(file=tag,paths=[{k:c[k] for k in ['start','end','destination','old','new','encoding']} for c in changes]))
    return bytes(data)

def run(args):
    p=subprocess.run([str(a) for a in args],capture_output=True,text=True)
    if p.returncode:raise RuntimeError(p.stdout+p.stderr)
    return p.stdout

def patch_xex(content,tag,work):
    source=work/(tag+'.input.xex');plain=work/(tag+'.plain.xex');source.write_bytes(content)
    original=work/(tag+'.original.pe');run([TOOL,'-b',original,source])
    image=original.read_bytes()
    changed=patch_strings(image,tag,True)
    if changed==image:return content
    run([TOOL,'-c','u','-e','u','-o',plain,source])
    b=plain.read_bytes();start=struct.unpack_from('>I',b,8)[0]
    # XexTool's "uncompressed" output uses basic stored/zero-fill blocks.
    # Re-encode those descriptors rather than treating its body as flat PE.
    from xex_container import rebuild
    changed_file=work/(tag+'.changed.pe');changed_file.write_bytes(changed)
    header=bytearray(b[:start])
    from xex_container import options
    fmt=options(header)[0x3ff]
    if struct.unpack_from('>H',header,fmt+6)[0]==1:
        position=0;materialize=False
        descriptors=list(range(fmt+8,fmt+struct.unpack_from('>I',header,fmt)[0],8))
        for descriptor in descriptors:
            stored,zeroes=struct.unpack_from('>II',header,descriptor)
            if any(changed[position+stored:position+stored+zeroes]):
                materialize=True
            position+=stored+zeroes
        if materialize:
            # XexTool's basic reader treats zeroSize==0 as the last block.
            # One complete stored block avoids an early terminator when code
            # grows into a formerly zero-filled executable reservation.
            for descriptor in descriptors:struct.pack_into('>II',header,descriptor,0,0)
            struct.pack_into('>II',header,descriptors[0],len(changed),0)
    rebuild(bytes(header),changed_file,plain)
    # XeLL loads before launch.xex can install its retail/dev image-key retry
    # hook. Match the known-working early runtime's unencrypted XEX format.
    encryption='d' if tag=='PeerPressure__OtherOS__BootXell.xex' else 'e'
    result=work/(tag+'.xex');run([TOOL,'-c','c','-e',encryption,'-o',result,plain])
    decoded=work/(tag+'.verify.pe');run([TOOL,'-b',decoded,result])
    assert decoded.read_bytes()==changed,'XEX round-trip changed image: '+tag
    return result.read_bytes()
