"""Extract published Set 19 reward tables into compact bundles. Bundle words: g gold, c component, ci finished item, cu component choice, rad radiant, art artifact, em emblem, crown, d1/d3/d5 duplicator, uN random N-cost, uNs2 two-star, n:Name champion, i:Name item, orb:Name, x nothing."""
import re,json
W='/tmp/claude-0/s/076394375056/scratchpad/web/'; OUT='/home/user/investor-council/tft-coach/data/tables19.json'
M=json.load(open('/home/user/investor-council/tft-coach/data/set19.json')); units={u['name'].split(' (')[0].lower():u['name'].split(' (')[0] for u in M['units']}; items={i['name'].lower():i['id'] for i in M['items']}
def word(n,k):
    l=n.lower().strip(); k=int(k)
    if 'gold coin' in l or l=='gold': return f'g{k}'
    if re.search(r'item remover|magnetic',l): return f'rm{k}'
    if 'reforger' in l: return f'rf{k}'
    if re.search(r'unique tactician|masterwork',l): return 'rad1' if 'masterwork' in l else 'x'
    if 'component anvil' in l: return f'cu{k}'
    if re.fullmatch(r'(random |unique )?components?',l): return f'c{k}'
    if re.search(r'radiant lucky item chest|unique radiant item|random radiant',l): return f'rad{k}'
    if re.search(r'lucky item chest|completed items?( anvil)?$|random craftable',l): return f'ci{k}'
    if 'artifact' in l: return f'art{k}'
    if l=='unique emblem': return f'em{k}'
    if l.endswith(' emblem'): return f'em:{n[:-7].strip()}'
    if 'tactician' in l: return f'crown{k}'
    if 'tiny champion dup' in l: return f'd1*{k}'
    if 'lesser champion dup' in l: return f'd3*{k}'
    if 'champion dup' in l: return f'd5*{k}'
    if l=='3-cost true damage champion': return f't3*{k}'
    m=re.fullmatch(r'(?:random|unique) (\d)-cost(?: champions?)?(?: (\d)-star)?',l)
    if m: return f'u{m[1]}s{m[2] or 1}*{k}'
    m=re.search(r'(silver|blue|gold|prismatic) orb \(stages? ([\d+\-]+)\)',l)
    if m: return f'orb:{m[1][0].upper()}{m[2]}*{k}'
    if l in('spatula','frying pan'): return {'spatula':'spat1','frying pan':'pan1'}[l]
    if l in items: return 'i:'+items[l]+f'*{k}'
    if l in units: return 'n:'+units[l]+f'*{k}'
    if l.startswith('radiant ') and l[8:] in items: return 'i:Radiant_'+items[l[8:]]+f'*{k}'
    print('unknown',repr(n)); return 'x'
T={}
# stage loot
s=re.sub(r'\s+',' ',open(W+'tf_loot.txt').read()); s=s[s.index('Stage 1 Loot'):]
for m in re.finditer(r'Stage (\d)\+? Loot(.*?)(?=Stage \d\+? Loot|$)',s):
    st,b=m[1],m[2]; head=b.split('[] ')[0]; rows=[]
    for cell,pct in re.findall(r'\| ((?:\[[^\]]+\](?: x\d+)? ?)+?)(?:Upgraded)? ?\| ([\d.]+)% ',head.replace('Loot | Odds','| ')): rows.append([0,float(pct),[word(n,k or 1) for n,k in re.findall(r'\[([^\]]+)\](?: x(\d+))?',cell)]])
    T['LOOT'+st]=rows
    for o in re.finditer(r'\[\] ((?:Silver|Blue|Gold|Prismatic) Orb \(Stages? [\d+\-]+\)) \[Cost Icon\] \d+ Est\. Value Contents \| Odds(.*?)(?=\[\] (?:Silver|Blue|Gold|Prismatic) Orb|$)',b):
        key=word(o[1],1)[4:-2]
        if 'ORB_'+key in T: continue
        R=[[0,float(p),[word(n,k or 1) for n,k in re.findall(r'\[([^\]]+)\](?: x(\d+))?',c)]] for c,p in re.findall(r'\| ((?:\[[^\]]+\](?: x\d+)? ?)+)\| ([\d.]+)%',o[2])]; tot=0; T['ORB_'+key]=[]
        for r in R:
            if tot<99.5: T['ORB_'+key].append(r); tot+=r[1]
# True Damage cashouts: "25% x9 [Gold Coin] Gold Coin"
s=re.sub(r'\s+',' ',open(W+'tf_true.txt').read()); s=s[s.index('True Damage Bling Cashouts')+26:s.index('How to Unlock Prismatic True Damage')]; rows=[]
for at,b in re.findall(r'(\d+) Bling \[Cost Icon\] \d+ Est\. Value (.*?)(?=\d+ Bling \[Cost|$)',s):
    for pct,c in re.findall(r'([\d.]+)% ((?:(?!\d+(?:\.\d+)?% ).)*)',b):
        got=re.findall(r'(?:x(\d+) )?\[([^\]]+)\]',c); got=[g for g in got if g[1] not in('True Damage',)]
        if int(at)==1000 and 'Random 5-cost 3-star' in c: got=[('1','Random 5-cost 3-star'),('1','Radiant Blue Buff')]
        rows.append([int(at),float(pct),[word(n,k or 1) for k,n in got]])
T['TRUEDMG']=rows
H=[(5,['g1']),(15,['d1*1']),(50,['g2']),(100,['g3']),(200,['d1*1','g1'])]; T['HYPE']=[[a,1,b] for a,b in H]+[[350,1,[w]] for w in('n:Elise*3','n:Sett*3','n:Zoe*3','n:Yunara*3','n:Renekton*2','n:Illaoi*2','n:Lucian*2','n:Karthus*2')]+[[450,1,['c1']],[600,1,['g9']]]+[[750,1,['n:'+n+'*1']] for n in('Ahri','Garen','Xayah','Locke','Shyvana')]+[[900,1,['g3','cu1']],[1050,1,['u4s1*1','u5s1*1']],[1300,1,['c2']]]+[[1600,1,['em:'+n]] for n in('Arcanist','Choreographer','Frontman','Hitmaker','Swiftstriker')]+[[2050,1,['u5s1*2']],[2400,1,['art1']],[2650,1,['g50']],[3750,1,['g80','crown2','rad5']]]
T['DICE']=[[0,1,['u1s1*3','u3s1*3','u2s1*6']],[0,1,['c4']],[0,1,['pan1','c2']],[0,1,['d3*3']],[0,.25,['crown1']],[0,.1,['g5','u5s1*2','crown1']]]; T['DIE']=[[0,1,['u1s1*3','u2s1*2']],[0,1,['c2']],[0,1,['g8']],[0,1,['d3*1','g3']],[0,1,['u3s1*2']],[0,1,['ci1']]]
T['CHAOS']=[[0,1,['i:ThiefsGloves*3']],[0,1,['rad3','g8']],[0,1,['ci3']],[0,1,['c6']],[0,1,['spat1','pan1','cu2']],[0,1,['g58']],[0,1,['roll40']],[0,1,['xp64']],[0,1,['golem']]]
T['EGG']=[[0,1,['g88','crown1']],[0,1,['crown2','i:ThiefsGloves*1','g30']],[0,1,['i:Artifact_InfinityForce*1','i:Artifact_ZhonyasParadox*1','i:Artifact_TheIndomitable*1','d5*1','g25']],[0,1,['crown1','i:Radiant_ThiefsGloves*1','i:ThiefsGloves*1','g25']],[0,1,['ci10','art1','g10','crown1']]]
T['WARPATH']=[[0,1,['u5s1*3','ci2','u4s1*3']]]; T['EXPEDITION']=[[0,1,['g15','cu1','rad1']]]
T['LADDER']=[[2,1,['g1']],[3,1,['g3']],[4,1,['g5']],[5,1,['c1']],[6,1,['g7']],[6,1,['u3s1*2']],[7,1,['cu3','g2']],[8,.43,['ci1']],[8,.57,['c2']],[9,1,['u5s1*2','g10','ci1']],[13,1,['g15','rad1']]]
T['TREASURE']=[[2,75,['g1']],[2,10,['n:Taric*1']],[2,10,['n:Zoe*1']],[2,5,['d1*1']],[3,10,['n:Ashe*1']],[3,10,['n:Renekton*1']],[3,5,['d3*1']],[3,10,['g2']],[3,65,['g1']],[4,5,['n:Syndra*1']],[4,50,['g1']],[4,20,['g2']],[4,5,['d3*1']],[4,15,['u2s1*1']],[4,5,['u3s1*1']],[5,10,['n:Graves*1']],[5,20,['g1']],[5,40,['g2']],[5,5,['d3*1']],[5,10,['u4s1*1']],[5,15,['u3s1*1']],[6,10,['n:Graves*1']],[6,10,['g1']],[6,50,['g2']],[6,15,['g3']],[6,5,['d3*1']],[6,10,['u4s1*1']]]
T['EIGHTBIT']=[[50,1,['g4']],[80,1,['d3*1','g4']],[125,1,['u5s1*1','u4s1*1']],[175,1,['i:ThiefsGloves*1']],[275,1,['ci1']],[500,1,['art1']],[700,1,['i:Radiant_SpearOfShojin*1','i:Radiant_InfinityEdge*1','i:Radiant_Deathblade*1']],[1000,1,['d5*9']]]
# Collab groups
s=re.sub(r'\s+',' ',re.sub(r'<[^>]+>',' ',re.sub(r'(?i)<img[^>]*>','[] ',re.sub(r'(?is)<(script|style|svg)\b.*?</\1>',' ',open([f for f in __import__('glob').glob(W+'*.html')+__import__('glob').glob(W+'tr_*.html') if 'collab' in f.lower()][0]).read())))) if __import__('glob').glob(W+'*collab*') else ''
G=[]
if s:
    import html as h; s=h.unescape(s); b=s[s.index('Group'):]
    for m in re.finditer(r'(?<![\d.])(\d{1,2}) ((?:\[\] [^\[\]]+? ?)+?)(?= \d{1,2} \[\]|  *Champions|$)',b): G.append([units.get(x.strip().lower()) for x in re.findall(r'\[\] ([^\[]+)',m[2])])
T['LOOT5']=T['LOOT4']; T['LOOT6']=[[0,1,['orb:S3+*1','orb:B4+*1','ci1']]]; G=[[x for x in g if x] for g in G][:40]; assert len(G)==40 and min(map(len,G))>3
json.dump(dict(source='tftflow.com and tftraits.com tables for patch 19.2, read 1 January 2027',tables=T,collab=G),open(OUT,'w'),ensure_ascii=False,indent=0)
for k,v in T.items(): print(k,len(v),'rows',round(sum(r[1] for r in v if r[0]==v[-1][0]),1),v[0][2][:4],end=' ; ')
print('\ncollab groups',len(G),G[:2])
