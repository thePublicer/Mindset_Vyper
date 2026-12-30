/* Compare the browser version with the desktop player: the same movies, the same text, the same end.  Needs Deno and "make web player tascheck".
 *   deno run --allow-read --allow-write --allow-run port/test/webcheck.js vyper.img WORKDIR */
const [img,dir]=Deno.args,enc=new TextEncoder(),dec=new TextDecoder();let bad=0;
const need=(w,ok)=>{console.log((ok?"ok    ":"WRONG ")+w);if(!ok)bad=1;};
const {instance}=await WebAssembly.instantiate(await Deno.readFile("build/web.wasm"),{env:{sin:Math.sin,cos:Math.cos,stop(){throw new Error("stopped");}}});
const vm=instance.exports,mem=vm.memory,str=p=>{const b=new Uint8Array(mem.buffer,p);return dec.decode(b.slice(0,b.indexOf(0)));};
const write=()=>{const p=vm.movie_write(),s=str(p);vm.release(p);return s;};
const read=s=>{const b=enc.encode(s),p=vm.reserve(b.length+1);new Uint8Array(mem.buffer,p,b.length+1).set([...b,0]);const e=vm.movie_read(p),r=e?str(e):"";vm.release(p);return r;};
const sh=(c,...a)=>{const r=new Deno.Command(c,{args:a}).outputSync();return{code:r.code,out:dec.decode(r.stdout)};};
const d=await Deno.readFile(img);new Uint8Array(mem.buffer,vm.disk_buffer(),d.length).set(d);need("disk known",!!vm.disk_ok());vm.new_disk();
/* made by the desktop code, played here */
for(const seed of [11,12]){const f=`${dir}/d${seed}.vtas`;sh("build/tascheck",img,"1.5",""+seed,f);const s=await Deno.readTextFile(f);
  const e=read(s);need(`desktop movie ${seed} opens ${e}`,!e);const t=performance.now();while(vm.run())vm.sound_count();
  need(`it plays exactly (${vm.movie_length()} fields in ${((performance.now()-t)/1000).toFixed(1)} s)`,!vm.out_of_step()&&vm.position()===vm.movie_length());need("and is written the same",write()===s);}
/* made here, with states and cheats, played by the desktop player */
let x=7;const rnd=n=>{x=Math.imul(x,1664525)+1013904223>>>0;return(x>>>8)%n;};vm.set_cheats(2);vm.new_disk();let loads=0;
while(vm.movie_length()<6000){if(!rnd(20))vm.set_joystick(rnd(64));if(!rnd(100))vm.press([0x3920,0x1970,0x1c0d,0x3920][rnd(4)]);if(!rnd(1500))vm.jump(rnd(9));if(!rnd(2000))vm.set_cheats(2|rnd(8));
  if(!rnd(300))vm.save_state(rnd(10));if(!rnd(900)&&vm.load_state(rnd(10))>0)loads++;rnd(9)?vm.run():vm.run_picture();vm.sound_count();}
const mine=write();await Deno.writeTextFile(dir+"/web.vtas",mine);const r=sh("build/player","--replay",img,dir+"/web.vtas");
need(`browser movie (${loads} states loaded) is exact in the desktop player`,r.code===0&&r.out.includes("exact:"));if(r.code)console.log(r.out);
need("it opens here too",!read(mine));while(vm.position()<500)vm.run();vm.save_state(3);while(vm.position()<900)vm.run();need("a state loads while watching",vm.load_state(3)===1&&vm.position()===500);
while(vm.run());need("and the movie is still exact",!vm.out_of_step());
need("a state of another movie is refused",!read(await Deno.readTextFile(dir+"/d11.vtas"))&&vm.load_state(3)===-1);
for(const [w,s] of [["another disk",mine.replace(/disk \w+/,"disk 1234abcd")],["a half file",mine.slice(0,mine.length>>1)],["not a movie","hello"],["a huge count",mine.replace(/\n(\d+) /,"\n99999999999 ")]])need(`refused, ${w}: ${read(s)}`,read(s)!=="");
need("a good file still opens after these",!read(mine));
const why={};let e=0;for(let i=0;i<200;i++){const b=[...mine];for(let j=0;j<3;j++)b[rnd(b.length)]=String.fromCharCode(1+rnd(126));const m=read(b.join(""));if(m){e++;const k=m.replace(/\d+/,"N");why[k]=(why[k]||0)+1;}}console.log(why);need("and after damaged ones",!read(mine));need(`${e} of 200 damaged files refused, no crash`,e>0);
need(`memory ${mem.buffer.byteLength>>20} MB`,mem.buffer.byteLength<100<<20);
Deno.exit(bad);
