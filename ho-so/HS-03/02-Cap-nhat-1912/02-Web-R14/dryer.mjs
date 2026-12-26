// Count heating time in normal use. The explicit TFT trial covers all six modes, never infer a temperature or switch a load.
// Only a validated T18 live packet may change this state.
import {deliver} from './notify.mjs'
const q=(env,sql,...args)=>env.USERS.prepare(sql).bind(...args)
const level=(seconds,first)=>seconds>=900?3+Math.floor((seconds-900)/180):seconds>=600?2:seconds>=first*60?1:0
const stage=n=>['idle','early','rest','urgent','repeat'][Math.min(n,4)]
const valid=m=>m?.kind==='sample'&&m.version==='T18'&&!!m.energy&&Number.isSafeInteger(m.t)&&
 Number.isSafeInteger(m.seq)&&m.seq>0&&/^[a-f0-9]{16}$/.test(m.boot)&&Array.isArray(m.loads)
// R10 sends [session,0] in cool mode. Use covered measurement time, not
// wall time from a browser timer. Wait for a fresh ON packet at >=45 s.
function filmAdvance(prev,m,base,mode,known,until){
 const delta=m.t-prev.t
 const covered=(m.energy.covered_us-prev.covered)/1000
 const same=prev.boot===m.boot&&prev.filmUntil===until
 const id=m.dryRun?.[0]||0
 const meta={...base,filmUntil:until}
 const reported=same&&prev.step===1
 if(!known||!Array.isArray(m.dryRun)){
  // Pause on uncertainty. Keep a sent latch but discard unconfirmed time.
  return {next:{...meta,status:'unknown',mode:null,step:reported?1:0,run:same?prev.run:null,
    sourceId:same?prev.sourceId:null,sourceMode:same?prev.sourceMode:null,ms:0}}
 }
 if(!mode)return {next:{...meta,status:'off',mode:0},event:reported?'ok':null}
 if(!id)return {next:{...meta,status:'unknown',mode:null}}
 const changedId=prev.sourceId&&id!==prev.sourceId&&((prev.sourceMode<=2)===(mode<=2))
 const sameRun=same&&prev.run&&!changedId
 const chain=sameRun&&prev.status==='on'&&delta>0&&delta<=23000&&
    prev.gaps===m.energy.gaps&&m.energy.pairs>prev.pairs&&covered>0&&Math.abs(delta-covered)<=3500
 const ms=chain?prev.ms+Math.min(delta,covered):0
 const run=sameRun?prev.run:'film-'+m.boot+'-'+m.seq
 const latched=sameRun&&reported
 const raised=!latched&&ms>=45000
 const next={...meta,status:'on',mode,run,sourceId:id,sourceMode:mode,ms,step:raised||latched?1:0,estimated:true,quick:false}
 return {next,raised,event:raised?'film':null}
}
export function advance(prev,m,first,filmUntil=0,filmFrom=0){
 if(!valid(m)||m.t<=prev.t||(prev.boot===m.boot&&m.seq<=prev.seq))return null
 const {t,boot,seq,energy:e}=m
 const base={boot,t,seq,gaps:e.gaps,covered:e.covered_us,pairs:e.pairs}
 const same=boot===prev.boot
 const mode=m.levels!=null?Number(m.levels[3]):-1
 // New boards send null on manual and uncertain results, [0,0] for confirmed OFF.
 // No field on the previous firmware. Its coarse branch is labelled as an estimate.
 const board=m.dryRun!==undefined
 const run=board?m.dryRun:null
 const known=mode>=0&&mode<=6&&m.loads[3]===(mode!==0)&&(!board||Array.isArray(run))
 // Keep legacy 60-minute sessions. A scheduled recording must explicitly
 // specify its own start, and lasts at most a day. Reject pre-start packets.
 const since=filmFrom||filmUntil-3600000
 if(since>=filmUntil-86400000&&m.t>=since&&filmUntil>m.t&&filmUntil>Date.now())
  return filmAdvance(prev,m,base,mode,known,filmUntil)
 const priorAlert=!!prev.step&&prev.run&&!prev.filmUntil
 if(!known){
  // Preserve the prior run only as an identity. Never count unobserved time.
  if(same&&prev.run&&!prev.filmUntil&&t-(prev.lastOn||prev.t)<=15000)
   return {next:{...prev,...base,status:'unknown',mode:null}}
  return {next:{...base,status:'unknown'},event:priorAlert?'gap':null}
 }
 if(!mode)return {next:{...base,status:'off',mode:0},event:priorAlert?'ok':null}
 const quick=board&&m.dryTest===true&&run[0]>0&&Number.isSafeInteger(run[1])&&run[1]>=0&&run[1]<90
 if(mode<=2&&!quick){
  // The motor is still running. End heat immediately, without a new alert.
  return {next:{...base,status:'cool',mode,step:0},event:priorAlert?(prev.quick?'trial_end':'cool'):null}
 }
 let key,ms
 if(board){
  key=boot+(quick?'-demo':'-s')+run[0]
  ms=run[1]*1000
  // Do not allow a backwards or impossibly fast board timer to trigger a message.
  if(same&&prev.run===key&&(ms<prev.ms||ms-prev.ms>Math.max(0,t-prev.lastOn)+4500))return null
 }else{
  const dt=t-prev.t,measured=(e.covered_us-prev.covered)/1000
  const chain=same&&!prev.filmUntil&&prev.status==='on'&&prev.estimated&&dt>0&&dt<=90000&&
    prev.gaps===e.gaps&&e.pairs>prev.pairs&&measured>0&&Math.abs(dt-measured)<=3500
  key=chain?prev.run:boot+'-w'+seq
  ms=chain?prev.ms+Math.min(dt,measured):0
 }
 const seconds=Math.floor(ms/1000)
 const sameRun=key===prev.run&&quick===!!prev.quick
 const oldStep=sameRun?prev.step:0,step=Math.max(oldStep,quick?Math.min(3,Math.floor(seconds/15)):level(seconds,first))
 const next={...base,lastOn:t,mode,ms,run:key,estimated:!board,quick,status:'on',step}
 // Only one notification for the most severe current level on reconnect.
 const raised=step>oldStep
 return {next,event:raised?stage(step):!sameRun&&priorAlert?(prev.quick?'trial_end':'gap'):null,raised}
}
function view(s,first){
 const on=s.status==='on'
 return {kind:'dryer',filmUntil:s.filmUntil||0,boot:s.boot,seq:s.seq,t:s.t,status:s.status,first,quick:on&&!!s.quick,stage:on?Math.min(3,s.step):0,
   seconds:on?Math.floor(s.ms/1000):0,mode:on||s.status==='cool'?s.mode:null,estimated:on&&s.estimated}
}
export async function monitor(env,m){
 if(!valid(m)||Date.now()-m.t>15000||m.t>Date.now()+3000)return
 // Optimistic version check across the scheduled reader and simultaneous viewers.
 for(let i=0;i<3;i++){
  const r=await env.USERS.prepare('SELECT s.rev,s.snapshot,c.first_min,c.film_until,c.film_from,c.rev AS config_rev,(c.destination IS NOT NULL) AS linked FROM dryer_state s JOIN dryer_config c ON c.id=s.id WHERE s.id=1').first()
  if(!r)return
  const prior=JSON.parse(r.snapshot)
  if(m.t===prior.t&&m.boot===prior.boot&&m.seq===prior.seq)return view(prior,r.first_min)
  const change=advance(prior,m,r.first_min,r.film_until,r.film_from)
  if(!change)return
  const {next,event,raised}=change
  const ops=[]
  const guard='(SELECT rev FROM dryer_state WHERE id=1)=? AND (SELECT rev FROM dryer_config WHERE id=1)=?'
  if(event){
   const s=raised?next:prior
   ops.push(q(env,"INSERT INTO station_events(kind,code,t,value,bound,rev) SELECT 'dryer',?,?,?,?,? WHERE "+guard,
    event,m.t,Math.floor((s.ms||0)/1000),s.mode||0,s.filmUntil?3:s.quick?2:s.estimated?1:0,r.rev,r.config_rev))
  }
  ops.push(q(env,'UPDATE dryer_state SET snapshot=?,rev=rev+1 WHERE id=1 AND '+guard,JSON.stringify(next),r.rev,r.config_rev))
  const result=await env.USERS.batch(ops)
  if(result.at(-1).meta.changes!==1)continue
  if(raised&&r.linked&&(!next.quick||next.step>=2)){
   try{await deliver(env,next,r.config_rev)}
   catch{console.error('dryer_channel_failed')}
  }
  return view(next,r.first_min)
 }
}
