// Не входит в установщик. Запуск из корня проекта с playwright-core в NODE_PATH.
// Проверяем только локальный прототип в отдельном временном профиле Edge.
const {chromium}=require('playwright-core'),{pathToFileURL}=require('url'),assert=require('node:assert/strict');
(async()=>{
const browser=await chromium.launch({executablePath:'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',headless:true});
try{
const p=await browser.newPage({viewport:{width:1024,height:720}});
const errors=[];p.on('pageerror',e=>{errors.push(e.message);console.log(e.message)});
p.setDefaultTimeout(3000);await p.goto(pathToFileURL(process.cwd()+'/prototype/Island.html').href);
const get=q=>p.locator(q),wait=n=>p.waitForTimeout(n),click=a=>get('main [data-a="'+a+'"]').first().click(),nav=a=>get('nav [data-a="'+a+'"]').click(),foot=a=>get('footer [data-a="'+a+'"]').click();
async function shot(name){
 await wait(550);let b=await get('#island').boundingBox();console.log(name,b.width,b.height);
 if(process.env.ISLAND_CAPTURE)await p.screenshot({path:process.env.ISLAND_CAPTURE+'/p-'+name+'.png',clip:{x:b.x-12,y:2,width:b.width+24,height:b.height+28}});
}
await shot('home');await foot('fold');await shot('mini');
await get('#mini').hover();await wait(640);await nav('settings');await shot('settings');await p.mouse.move(900,600);await wait(1150);assert(await get('.settings').isVisible());
await click('part2');await get('[data-k=net]').uncheck();assert.equal(await get('nav [data-a=net]').count(),0);
await click('back');assert(await get('.hero').isVisible());
await nav('pin');await nav('cpu');await shot('cpu');await click('detail');await shot('detail');assert.equal(await get('nav [data-a=music]').count(),0);
await nav('home');await click('next');await click('toggle');
await get('[data-k=progress]').press('Home');await get('[data-k=progress]').press('ArrowRight');
assert.equal(await get('#time').textContent(),'0:01');
await click('heart');await click('shuffle');await click('repeat');
for(const key of ['shuffle','heart'])assert.equal(await get('[data-a='+key+']').getAttribute('aria-pressed'),'true');
assert.equal(await get('[data-a=repeat]').getAttribute('aria-pressed'),'false');
await click('shuffle');await click('repeat');await click('sound');
await get('[data-k=volume]').press('End');assert.equal(await get('.sound output').textContent(),'100%');
await get('[data-k=source]').selectOption('1');await nav('clock');await nav('home');
assert.equal(await get('[data-k=source]').inputValue(),'1');assert.equal(await get('#time').textContent(),'0:01');
await shot('player');await click('queue');await click('track0');assert.equal(await get('.info h3').textContent(),'GET OUT OF MY HEAD');
assert.equal(await get('[data-a=heart]').getAttribute('aria-pressed'),'false');
await click('next');await click('prev');await click('next');await foot('session');
assert.equal(await get('.song').count(),0);await foot('session');
assert.equal(await get('.info h3').textContent(),'Тихий океан');
await nav('device');await shot('device');await get('.card [data-a=device]').click();await shot('screen');await nav('clock');await click('start');await shot('timer');await click('stop');
await nav('game');await foot('game');await shot('game');await nav('bell');await foot('note');await click('read');await nav('home');await nav('pin');
await p.mouse.move(900,600);await wait(450);assert(await get('.hero').isVisible());await wait(1150);assert(await get('#mini').isVisible());
await foot('fold');await nav('settings');await click('part2');await get('[data-k=net]').check();await click('part0');
await get('[data-k=theme]').selectOption('1');await shot('violet');
await get('[data-k=theme]').selectOption('0');await click('back');await nav('net');await foot('traffic');await shot('network');
const pos=await get('[data-k=limit]').boundingBox();await p.mouse.move(pos.x+20,pos.y+6);await p.mouse.down();await p.mouse.move(960,600);await wait(1200);assert(await get('#shell').isVisible());await p.mouse.up();
await wait(350);await get('nav').hover();await wait(900);assert(await get('#shell').isVisible());
await nav('settings');await p.setViewportSize({width:390,height:660});await wait(650);
assert(await get('#island').evaluate(el=>el.offsetWidth<=innerWidth));await click('back');await nav('home');await wait(500);
assert(await get('#view').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
assert.deepEqual(errors,[]);console.log('PASS');
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
