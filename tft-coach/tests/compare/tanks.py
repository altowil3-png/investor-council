import re,html,glob,json,collections,statistics as st,os
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..')+'/'
M=json.load(open(R+'data/set19.json')); names={}
for u in M['units']: names.setdefault(u['name'].split(' (')[0],u['id'])
it={i['name'].lower():i['id'] for i in M['items'] if i['kind']==1}; mine=collections.defaultdict(dict)
for l in open(R+'build/tank.txt'): a=l.split(); mine[a[0]][a[1]]=float(a[2])
R=[]; D=collections.defaultdict(list)
for f in glob.glob('/tmp/claude-0/s/076394375056/scratchpad/web/ch/*.html'):
    s=re.sub(r'\s+',' ',html.unescape(re.sub(r'<[^>]+>',' ',re.sub(r'(?is)<(script|style|svg)\b.*?</\1>',' ',open(f).read())))); n=re.search(r'Champions / (.+?) \1',s); d=re.search(r'([\d,]+) effective health ?★',s); k=re.search(r'in effective health, with no other item\. (.*?) Builds by level',s)
    i=names.get(n[1]) if n else None
    if not(d and i in mine): continue
    b=int(d[1].replace(',','')); R.append((mine[i]['-']/b,n[1],round(mine[i]['-']),b))
    for a,v in re.findall(r"([A-Z][A-Za-z' ]+?) ?\+([\d,]+)",k[1] if k else ''):
        j=it.get(a.strip().lower())
        if j: D[j].append((mine[i][j]-mine[i]['-'])/b-int(v.replace(',',''))/b)
R.sort(); med=st.median(x[0] for x in R); print(len(R),'tanks; median ratio',round(med,2),'within 20%:',sum(abs(x[0]/med-1)<.2 for x in R)); print('LOW',[x[1:]+(round(x[0],2),) for x in R[:7]]); print('HIGH',[x[1:]+(round(x[0],2),) for x in R[-7:]])
print(' | '.join(f"{k} {st.median(v):+.2f} n{len(v)}" for k,v in sorted(D.items(),key=lambda x:st.median(x[1]))))
