"""Cuts the four fonts of the app out of the variable fonts Saira and Overpass (SIL Open Font License).

    python Tools/Interface/make_fonts.py <Saira[wdth,wght].ttf> <Overpass[wght].ttf>

Both files come from github.com/google/fonts (ofl/saira, ofl/overpass). Needs fonttools.
"""
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont as I
import sys,os
ROOT=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); o=os.path.join(ROOT,'Content','UI','Fonts'); os.makedirs(o,exist_ok=True)
def mk(src,axes,name,asc,desc,fam,sty):
    f=TTFont(src); f=I(f,axes); u=f['head'].unitsPerEm
    for t,a,d,g in (('hhea','ascent','descent','lineGap'),):
        h=f[t]; h.ascent=int(asc*u); h.descent=-int(desc*u); h.lineGap=0
    q=f['OS/2']; q.sTypoAscender=int(asc*u); q.sTypoDescender=-int(desc*u); q.sTypoLineGap=0; q.usWinAscent=int(max(asc,1)*u); q.usWinDescent=int(max(desc,.25)*u)
    n=f['name']
    for r in list(n.names):
        if r.nameID in (1,16): n.setName(fam,r.nameID,r.platformID,r.platEncID,r.langID)
        if r.nameID in (2,17): n.setName(sty,r.nameID,r.platformID,r.platEncID,r.langID)
        if r.nameID==4: n.setName(fam+' '+sty,4,r.platformID,r.platEncID,r.langID)
        if r.nameID==6: n.setName(fam.replace(' ','')+'-'+sty.replace(' ',''),6,r.platformID,r.platEncID,r.langID)
    f.save(f'{o}/{name}.ttf'); print(name,os.path.getsize(f'{o}/{name}.ttf'),u,f['OS/2'].sCapHeight)
S,O=sys.argv[1],sys.argv[2]
# line height: titles 1.05, text 1.35 of the size, as in the approved design
mk(S,{'wdth':78,'wght':600},'Title',.84,.21,'TLDM Title','SemiBold')
mk(S,{'wdth':72,'wght':700},'Number',.80,.20,'TLDM Number','Bold')
mk(O,{'wght':400},'Text',.99,.36,'TLDM Text','Regular')
mk(O,{'wght':650},'TextBold',.99,.36,'TLDM Text','Bold')
