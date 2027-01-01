import re,html,glob,json,collections,os
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')+'/'
M=json.load(open(R+'data/set19.json')); names={}
for u in M['units']: names.setdefault(u['name'].split(' (')[0],u['id'])
alias={'K/DA Akali':'DA_AkaliKDA19','True Damage Akali':'DA_Akali_TrueDamage19'}; it={i['name'].lower():i['id'] for i in M['items'] if i['kind']==1}
mine=collections.defaultdict(dict); base={}
for l in open(R+'build/dpsi.txt'): a=l.split(); mine[a[0]][a[1]]=float(a[3]); base[a[0]]=float(a[2])
D=collections.defaultdict(list); rho=[]
for f in glob.glob('/tmp/claude-0/s/076394375056/scratchpad/web/ch/*.html'):
    s=re.sub(r'\s+',' ',html.unescape(re.sub(r'<[^>]+>',' ',re.sub(r'(?is)<(script|style|svg)\b.*?</\1>',' ',open(f).read())))); n=re.search(r'Champions / (.+?) \1',s); d=re.search(r'([\d,]+) DPS ?★',s); k=re.search(r'in DPS, with no other item\. (.*?) Builds by level',s)
    if not(n and d and k): continue
    i=alias.get(n[1]) or names.get(n[1]); b=int(d[1].replace(',','')); got=[(x.strip(),int(y.replace(',',''))) for x,y in re.findall(r"([A-Z][A-Za-z' ]+?) ?\+([\d,]+)",k[1])]
    if i not in mine or base[i]<=0 or base[i]>5000: continue
    for nmi,v in got:
        j=it.get(nmi.lower())
        if j: D[j].append((mine[i][j]/base[i])-(v/b))
        if j: rho.append((v/b,mine[i][j]/base[i]))
import statistics as st
mx=[a for a,_ in rho]; my=[b for _,b in rho]; n=len(rho); c=sum((a-st.mean(mx))*(b-st.mean(my)) for a,b in rho)/n/st.pstdev(mx)/st.pstdev(my); print(n,'champion-item pairs; average gain real',round(st.mean(mx),2),'mine',round(st.mean(my),2),'correlation',round(c,2))
print('item: mine minus real (share of base damage)'); print(' | '.join(f"{k} {st.median(v):+.2f} n{len(v)}" for k,v in sorted(D.items(),key=lambda x:st.median(x[1]))))
