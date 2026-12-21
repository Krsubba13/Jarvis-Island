// Отдельный профиль Edge, одно локальное окно и односторонний канал stdout.
// На страницу не передаются пути, дескрипторы, данные ввода или права Node.
const {spawn}=require('node:child_process');
const {join}=require('node:path');
const {pathToFileURL}=require('node:url');
const {createInterface}=require('node:readline');
const {chromium}=require('playwright-core');
const check=process.argv.includes('--check');
const url=pathToFileURL(join(__dirname,'Island.html')).href;
async function main(){
 const browser=await chromium.launch({channel:'msedge',headless:check});
 let child;
 try{
  const page=await browser.newPage({viewport:null});
  await page.goto(url);
  await page.locator('footer [data-a=fold]').click();
  const done=new Promise(resolve=>page.once('close',resolve));
  child=spawn(join(__dirname,'../build/Release/IslandSignals.exe'),[String(process.pid)],{windowsHide:true,stdio:['ignore','pipe','inherit']});
  const exit=new Promise((resolve,reject)=>{
   child.once('error',reject);
   child.once('exit',code=>code===0?resolve():reject(new Error('IslandSignals stopped: '+code)));
  });
  const seen=new Set();
  const pump=(async()=>{
   for await(const line of createInterface({input:child.stdout})){
    if(page.isClosed()||page.url()!==url)break;
    const [type,raw,flag]=line.split(' ');
    if(!((type==='layout'&&/^[A-Z]{2,3}$/.test(raw))||(type==='audio'&&/^([0-9]{1,2}|100)$/.test(raw)&&/^[01]$/.test(flag))))continue;
    const detail={type,value:type==='audio'?Number(raw):raw,mute:flag==='1'};
    const initial=!seen.has(type);
    await page.evaluate(({detail,initial,expected})=>{
     if(location.href!==expected)return;
     window.dispatchEvent(new CustomEvent(initial?'island-initial':'island-signal',{detail}));
     const badge=document.querySelector('footer span');
     badge.textContent='Windows · демо';
    },{detail,initial,expected:url});
    seen.add(type);
    if(check&&seen.size===2){
     // Повторяем входные данные через обработчик. Системное состояние не меняется.
     await page.evaluate(()=>window.dispatchEvent(new CustomEvent('island-signal',{detail:{type:'audio',value:42,mute:true}})));
     await page.locator('#hud[data-kind=mute]').waitFor({timeout:2000});
     console.log('Windows layout and audio received, simulated mute rendered');
     break;
    }
   }
  })();
  let timeout;
  try{
   const tasks=[done,exit,pump];
   if(check)tasks.push(new Promise((_,reject)=>{timeout=setTimeout(()=>reject(new Error('Missing Windows events')),8000)}));
   await Promise.race(tasks);
  }finally{clearTimeout(timeout)}
 }finally{
  if(child?.pid)child.kill();
  await browser.close();
 }
}
main().catch(e=>{console.error(e.message);process.exitCode=1});
