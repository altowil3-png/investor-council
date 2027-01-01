"""Damage per second against the published figures. Run build/dps first (see README.md).
--write renews the corrections in data/fit19.json: half-way, only for champions already in that table, and only while they stay more than 20% away whether or not
the fighters' attack speed by stage is counted. Left out because the published figure leaves part of the ability out:
Smeech (does not move with attack speed, so no Beats), Jhin (matches his first three sequences, without the pierce and violins that stay), Lucian (gains from Encore as if he fired one shot, not two)."""
import re,html,glob,json,sys,os,statistics as st
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')+'/'; W='/tmp/claude-0/s/076394375056/scratchpad/web/ch/'; M=json.load(open(R+'data/set19.json')); names={}; nm={u['id']:u['name'] for u in M['units']}
for u in M['units']: names.setdefault(u['name'].split(' (')[0],u['id'])
alias={'K/DA Akali':'DA_AkaliKDA19','True Damage Akali':'DA_Akali_TrueDamage19'}; real={}
for f in glob.glob(W+'*.html'):
    s=re.sub(r'\s+',' ',html.unescape(re.sub(r'<[^>]+>',' ',re.sub(r'(?is)<(script|style)\b.*?</\1>',' ',open(f).read())))); n=re.search(r'Champions / (.+?) \1',s); d=re.search(r'([\d,]+) DPS ?★',s)
    if n and d: real[alias.get(n[1]) or names.get(n[1])]=int(d[1].replace(',',''))
def show(f):
    mine={l.split()[0]:(float(l.split()[1]),float(l.split()[2])) for l in open(R+'build/'+f)}; L=sorted((mine[i][0]/v,i,round(mine[i][0]),v,mine[i][1]) for i,v in real.items() if i in mine); med=st.median(x[0] for x in L)
    print(f,':',len(L),'compared; median ratio',round(med,2)); line=lambda q: ' | '.join(f'{nm[i]} {a}/{b} x{r/med:.2f} casts{c:.1f}' for r,i,a,b,c in q)
    print('LOW ',line(x for x in L if x[0]<med*.8)); print('HIGH',line(x for x in L if x[0]>med*1.2)); print('within 20% of median:',sum(abs(x[0]/med-1)<.2 for x in L),'of',len(L)); return {i:r/med for r,i,*_ in L}
show('dps.txt'); raw=show('dps_raw.txt')
if "--write" in sys.argv:
    old=json.load(open(R+'data/fit19.json'))['fit']; slow={l.split()[0]:float(l.split()[3]) for l in open(R+'build/dps_raw.txt')}; m0=st.median(slow[i]/v for i,v in real.items() if i in slow); fit={}
    for i in old:
        if i not in raw or i in ('DA_Smeech19','DA_Jhin19','DA_Lucian19'): continue
        r=min((raw[i],slow[i]/real[i]/m0),key=lambda q:abs(q-1))
        if abs(r-1)>.2: fit[i]=round(max(-.3,min(.35,(1/r)**.5-1)),3)
    json.dump(dict(source="published damage per second (tftraits.com, patch 19.2) against build/dps raw, square root of the ratio",fit=dict(sorted(fit.items(),key=lambda q:-q[1]))),open(R+'data/fit19.json','w'),indent=0); print('corrections',len(fit),fit)
