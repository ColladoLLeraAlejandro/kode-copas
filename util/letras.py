# Saca de Outfit ExtraBold (licencia OFL) las letras que usa la app, como trazados.
import sys, os
from fontTools.ttLib import TTFont
from fontTools.pens.recordingPen import DecomposingRecordingPen
b=os.path.expanduser('~/juegos/kode-copas/')
A=b+'herramientas/kode-sdk/components/kui/fonts/assets/'
t=TTFont(A+'Outfit-ExtraBold.ttf'); gs=t.getGlyphSet(); cm=t.getBestCmap()
chars=''.join(chr(c) for c in range(32,127))+'áéíóúüñÁÉÍÓÚÑ¿¡·'
o=[]; L=[]
for ch in chars:
    if ord(ch) not in cm: print('falta',ch); continue
    g=gs[cm[ord(ch)]]; p=DecomposingRecordingPen(gs); g.draw(p); ini=len(o)
    for op,a in p.value:
        r=lambda q:[round(q[0]),round(q[1])]
        if op=='moveTo': o+= [0]+r(a[0])
        elif op=='lineTo': o+=[1]+r(a[0])
        elif op=='qCurveTo':
            assert a[-1] is not None
            pts=list(a)
            for i in range(len(pts)-1):
                c=pts[i]; e=pts[i+1] if i==len(pts)-2 else ((pts[i][0]+pts[i+1][0])/2,(pts[i][1]+pts[i+1][1])/2)
                o+=[2]+r(c)+r(e)
        elif op=='closePath': pass
        else: raise SystemExit(op)
    L.append((ord(ch),round(g.width),ini,len(o)-ini,ch))
with open(b+'app/main/letras.h','w') as f:
    f.write('/* SPDX-License-Identifier: OFL-1.1\n * Generado por herramientas/letras.py desde Outfit ExtraBold (SIL Open Font License). */\n#ifndef LETRAS_H_\n#define LETRAS_H_\n#include <stdint.h>\ntypedef struct { uint16_t cod, avance; uint32_t ini; uint16_t largo; } letra_t;\n')
    f.write(f'#define LETRAS_N {len(L)}\nextern const letra_t LETRAS[LETRAS_N];\nextern const int16_t LETRAS_TRAZOS[];\n#endif\n')
with open(b+'app/main/letras.c','w') as f:
    f.write('/* SPDX-License-Identifier: OFL-1.1 */\n#include "letras.h"\nconst letra_t LETRAS[LETRAS_N] = {\n')
    for c,w,i,n,ch in L: f.write(f'  {{ {c}, {w}, {i}, {n} }},\n')
    f.write('};\nconst int16_t LETRAS_TRAZOS[] = {\n')
    for i in range(0,len(o),20): f.write(','.join(map(str,o[i:i+20]))+',\n')
    f.write('};\n')
print(len(L),'letras',len(o)*2,'bytes')
