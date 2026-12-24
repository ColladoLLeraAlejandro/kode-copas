# Monta la imagen que arranca el emulador: cargador + tabla + la app en el primer hueco de app.
import json, struct, sys, os
o=os.path.expanduser('~/juegos/kode-copas/'+(os.environ.get('APP') or 'app')+'/build/')
cfg=json.load(open(o+'config/sdkconfig.json')); rd=lambda p:open(o+p,'rb').read()
t=rd('partition_table/partition-table.bin'); hueco=None
for i in range(0,len(t),32):
    e=t[i:i+32]
    if e[:2]!=b'\xaa\x50': break
    ty,st,of,sz=struct.unpack('<BBII',e[2:12])
    print(e[12:28].rstrip(b'\0').decode(),ty,hex(st),hex(of),hex(sz))
    if ty==0 and (hueco is None or st==0): hueco=(of,sz)
app=rd('copas.bin'); assert len(app)<=hueco[1]
im=bytearray(b'\xff'*(32<<20))
for at,d in ((cfg['BOOTLOADER_OFFSET_IN_FLASH'],rd('bootloader/bootloader.bin')),(cfg['PARTITION_TABLE_OFFSET'],t),(hueco[0],app)): im[at:at+len(d)]=d
open(sys.argv[1],'wb').write(im); print('imagen',sys.argv[1],'app',len(app))
