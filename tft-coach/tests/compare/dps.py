import re,html,glob,json,math,sys
M=json.load(open('/home/user/investor-council/tft-coach/data/set19.json')); W='/tmp/claude-0/s/076394375056/scratchpad/web/ch/'; names={}
for u in M['units']: names.setdefault(u['name'].split(' (')[0],u['id'])
alias={'K/DA Akali':'DA_AkaliKDA19','True Damage Akali':'DA_Akali_TrueDamage19'}; real={}
for f in glob.glob(W+'*.html'):
    s=re.sub(r'\s+',' ',html.unescape(re.sub(r'<[^>]+>',' ',re.sub(r'(?is)<(script|style)\b.*?</\1>',' ',open(f).read())))); n=re.search(r'Champions / (.+?) \1',s); d=re.search(r'([\d,]+) DPS ?★',s)
    if n and d: real[alias.get(n[1]) or names.get(n[1])]=int(d[1].replace(',',''))
mine={l.split()[0]:(float(l.split()[1]),float(l.split()[2])) for l in open('/home/user/investor-council/tft-coach/build/dps.txt')}
nm={u['id']:u['name'] for u in M['units']}; R=[(mine[i][0]/v,nm[i],round(mine[i][0]),v,mine[i][1]) for i,v in real.items() if i in mine]; R.sort(); med=R[len(R)//2][0]
print(len(R),'compared; median ratio',round(med,2)); lo=[x for x in R if x[0]<med*.7]; hi=[x for x in R if x[0]>med*1.4]; print('LOW ',' | '.join(f'{n} {a}/{b} x{r:.2f} casts{c:.1f}' for r,n,a,b,c in lo)); print('HIGH',' | '.join(f'{n} {a}/{b} x{r:.2f} casts{c:.1f}' for r,n,a,b,c in hi)); print('within 20% of median:',sum(abs(x[0]/med-1)<.2 for x in R),'of',len(R))

# Half-way correction for champions still more than 20% away from the published figure (percent-health champions excluded).
if "--write" in sys.argv:
    fit = {i: round(max(-.3, min(.35, (1 / r) ** .5 - 1)), 3) for i, r in ((next(k for k, v in nm.items() if v == x[1]), x[0]) for x in R) if r < 5 and abs(r - 1) > .2 and i != 'DA_Bard19'}      # Bard's published figure seems to include his horn's mana without its cost
    json.dump(dict(source="published damage per second (tftraits.com, patch 19.2) against build/dps, square root of the ratio", fit=fit), open('/home/user/investor-council/tft-coach/data/fit19.json', 'w'), indent=0); print("corrections", len(fit), fit)
