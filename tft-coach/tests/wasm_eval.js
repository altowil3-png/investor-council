// Dumps browser-build network outputs for tests/test_wasm.py
const fs=require('fs'),D=require('path').join(__dirname,'../web/');
const f16=b=>{const u=new Uint16Array(b),o=new Float32Array(u.length);for(let i=0;i<u.length;i++){const h=u[i],s=h>>15?-1:1,e=h>>10&31,m=h&1023;o[i]=s*(e?2**(e-15)*(1+m/1024):2**-14*(m/1024))}return o};
(async()=>{const mod=await WebAssembly.compile(fs.readFileSync(D+'tft.wasm'));console.log(WebAssembly.Module.imports(mod).map(x=>x.module+'.'+x.name).join(' '));
let X;const imp={};for(const i of WebAssembly.Module.imports(mod))(imp[i.module]??={})[i.name]=(...a)=>{if(i.name==='clock_time_get')return 0;return 0};
const ins=await WebAssembly.instantiate(mod,imp);X=ins.exports;X._initialize?.();
const info=JSON.parse(fs.readFileSync(D+'set.json'))[0],txt=new TextEncoder().encode(info.data),ab=b=>b.buffer.slice(b.byteOffset,b.byteOffset+b.length);
const put=a=>{const p=X.w_alloc(a.byteLength);new Uint8Array(X.memory.buffer,p,a.byteLength).set(new Uint8Array(a.buffer,a.byteOffset,a.byteLength));return p};
const r=new Float32Array(ab(fs.readFileSync(D+'rate.bin'))),w=f16(ab(fs.readFileSync(D+'mind.bin')));
console.log('init',X.w_init(put(txt),txt.length,put(r),put(w),info.hid,info.k));
let t=Date.now();console.log('tables 4-1:',X.w_tables(4,2,4,1),Date.now()-t,'ms');let n=X.w_state(0,2),o=new Int32Array(X.memory.buffer,X.w_out(),n);console.log([...o].slice(0,15).join(' '));
const R=[];for(let seat=0;seat<8;seat++)for(let t=0;t<4;t++){const m=X.w_eval(t,seat),f=new Float32Array(X.memory.buffer,X.w_frames(),m),i=new Int32Array(X.memory.buffer,X.w_out(),153);R.push({f:[...f],i:[...i]})}fs.writeFileSync(process.argv[2],JSON.stringify(R))})().catch(e=>console.log('FAIL',e));
