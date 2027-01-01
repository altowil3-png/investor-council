// Finds practice positions where the choice really matters. usage: node make_bank.js SHARD SHARDS SECONDS OUT
const fs=require('fs'),path=require('path'),D=__dirname+'/';const [sh,ns,sec,outf]=[+process.argv[2],+process.argv[3],+process.argv[4],process.argv[5]];
global.fetch=async u=>{const b=fs.readFileSync(path.join(D,path.basename(new URL(u).pathname)));return{ok:true,arrayBuffer:async()=>b.buffer.slice(b.byteOffset,b.byteOffset+b.length),json:async()=>JSON.parse(b)}};
const makeEngine=new Function(fs.readFileSync(D+'worker.js','utf8').replace('typeof WorkerGlobalScope','typeof __none')+';return makeEngine')();
const src=fs.readFileSync(D+'app.js','utf8'),NEED=[0,2,2,6,10,20,36,60,68,68,9999],SPOTS=eval(src.match(/SPOTS = (\[\[.*?\]\])/)[1]);const plansFor=new Function('NEED','return '+src.match(/function plansFor[\s\S]*?return P;\n}/)[0])(NEED);
(async()=>{const E=makeEngine('http://x/');await E('init');const out=[],t0=Date.now();let seen=0;
for(let seed=sh+1;Date.now()-t0<sec*1000;seed+=ns){const[stage,round]=SPOTS[Math.floor(seed/ns)%SPOTS.length];if(!await E('tables',{stage,round,n:1,seed}))continue;const seat=seed%8,st=await E('state',{t:0,seat});if(st.foes[seat][0]<=0||st.hp<12)continue;const P=plansFor(st.level,st.xp,st.gold);if(P.length<3)continue;seen++;
const run=async(a,n)=>{const R=[];for(const p of P)R.push(await E('rollouts',{seat,seeds:Array.from({length:n},(_,i)=>a+i),ts:Array(n).fill(0),level:p.level,floor:p.floor}));return R.map(r=>r.reduce((x,y)=>x+y,0)/n)};
const A=await run(50000,40),spread=Math.max(...A)-Math.min(...A);if(spread<.7)continue;const B=await run(90000,120),b=B.indexOf(Math.min(...B)),gap=Math.max(...B)-B[b];if(gap<.5)continue;out.push([stage,round,seed,seat,+gap.toFixed(2),b,P[b].level?(P[b].floor==null?'level':'both'):P[b].floor==null?'save':'roll']);}
fs.writeFileSync(outf,JSON.stringify(out));console.log('shard',sh,'kept',out.length,'of',seen)})();
