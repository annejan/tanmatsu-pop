#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Makes the engine's sources as the badge's build has them: applies the
# pop_patch() calls of components/sdlpop/CMakeLists.txt.
#   patch.py <output folder>

import os, re, sys
P=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../components/sdlpop/')
t=open(P+'CMakeLists.txt').read()
i=0;res={}
for m in re.finditer(r'^\s+pop_patch\((\w+)',t,re.M):
    p=m.end();a=[]
    while True:
        c=t[p]
        if c.isspace(): p+=1;continue
        if c=='#': p=t.index('\n',p);continue
        if c==')':break
        assert c=='"',t[p:p+40]
        p+=1;s=''
        while t[p]!='"':
            if t[p]=='\\':
                p+=1;s+={'t':'\t','n':'\n'}.get(t[p],t[p])
            else:s+=t[p]
            p+=1
        p+=1;a.append(s.replace('@SEMI@',';'))
    res[m[1]]=a
out=sys.argv[1]
for n in 'main data seg000 seg001 seg002 seg003 seg004 seg005 seg006 seg007 seg008 seg009 seqtbl replay options lighting screenshot menu midi stb_vorbis'.split():
    x=open(P+'SDLPoP/src/'+n+'.c').read()
    a=res.get(n,[])
    for o,w in zip(a[::2],a[1::2]):
        assert x.count(o)==1,(n,o); x=x.replace(o,w)
    open(f'{out}/{n}.c','w').write(x)
print({k:len(v)//2 for k,v in res.items()})
