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
const scrollToGroup=i=>get('#group'+i).evaluate(x=>x.scrollIntoView({block:'start'}));
assert.equal(await get('#island').getAttribute('data-fx'),'glow');
await shot('home');
assert.equal(await get('#island').evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(0, 0, 0)');await foot('fold');await shot('mini');
for(const [a,kind] of [['language','layout'],['up','volume'],['mute','mute']]){
 await foot(a);await shot(kind);assert.equal(await get('#hud').getAttribute('data-kind'),kind);assert.equal(await get('#island').getAttribute('data-fx'),'glow')
}
await foot('mute');await wait(1900);assert(!(await get('#hud').evaluate(el=>el.classList.contains('show'))));
await get('#mini').hover();await wait(640);await nav('settings');await shot('settings');assert.equal(await get('[data-k=theme]').inputValue(),'5');await scrollToGroup(6);await shot('oled-motion');assert.equal((await get('#island').boundingBox()).width,422);assert.equal(await get('.rail').count(),0);await p.mouse.move(900,600);await wait(1150);assert(await get('.settings').isVisible());
await scrollToGroup(2);await get('[data-k=net]').uncheck();assert.equal(await get('nav [data-a=net]').count(),0);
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
await nav('device');await shot('device');await get('.card [data-a=device]').click();await shot('screen');await nav('clock');
for(const n of [5,10,15,30]){await click('min'+n);assert.equal(await get('#dial b').textContent(),String(n).padStart(2,'0')+':00')}
await click('minusminutes');await get('[data-unit-key=minutes]').fill('25');await click('plussec');assert.equal(await get('#dial b').textContent(),'25:01');await click('minussec');
await shot('presets');
const dial=await get('#dial b').boundingBox();assert(Math.abs(dial.x+dial.width/2-512)<2&&dial.height>45);await click('start');await click('pauseTimer');await click('start');await shot('timer');await click('calendar');await shot('calendar');
const month=await get('.calendar h3').textContent();await click('nextMonth');assert.notEqual(await get('.calendar h3').textContent(),month);
await click('prevMonth');assert.equal(await get('.days .today').count(),1);await click('timer');await click('stop');
await click('watch');await click('watchRun');await wait(250);await click('watchRun');assert.notEqual(await get('#watch').textContent(),'00:00.00');await shot('watch');await click('watchClear');await click('timer');
await nav('design');await shot('design');await click('palette9');await click('ink3');await click('backdrop0');await click('palette0');
await nav('game');await shot('game');await click('skin2');await click('rest2');await get('[data-k=gaming]').check();await foot('game');await shot('gameplay');
assert.equal(await get('.metricPicker button').count(),12);
await click('metric-gpu');await foot('fold');await shot('game-mini');
assert.equal(await get('#mini [data-metric]').count(),3);
await wait(4000);assert(await get('#mini [data-metric=gpu]').isVisible());
await foot('fold');await nav('pin');await click('metric-gpu');await nav('bell');await foot('note');await click('read');await nav('home');await nav('pin');
await p.mouse.move(900,600);await wait(450);assert(await get('.hero').isVisible());await wait(1150);assert(await get('#mini').isVisible());
await foot('fold');await nav('settings');await scrollToGroup(2);await get('[data-k=net]').check();await scrollToGroup(0);
await get('[data-k=theme]').selectOption('1');await shot('violet');
await get('[data-k=theme]').selectOption('0');await click('back');await nav('net');await foot('traffic');await shot('network');
const pos=await get('[data-k=limit]').boundingBox();await p.mouse.move(pos.x+20,pos.y+6);await p.mouse.down();await p.mouse.move(960,600);await wait(1200);assert(await get('#shell').isVisible());await p.mouse.up();
await wait(350);await get('nav').hover();await wait(900);assert(await get('#shell').isVisible());
await nav('settings');
const field=k=>get('[data-k="'+k+'"]'),choose=(k,i)=>field(k).selectOption(String(i));
await scrollToGroup(1);await shot('panel');await field('delay').press('End');assert.equal(await field('delay').inputValue(),'5000');
await field('pin').check();await choose('side',0);await choose('edge',1);await wait(450);
const corner=await get('#island').boundingBox();assert.equal(corner.x,12);assert(Math.abs(corner.y+corner.height-638)<1);
await choose('side',2);await choose('edge',0);await choose('side',1);
await scrollToGroup(5);
for(let i=0;i<9;i++){await choose('shape',i);assert.equal(await get('#group5 .meter').count(),3)}
await field('gpuLoad').uncheck();await field('vramLoad').check();await choose('shape',1);await shot('indicators');
await scrollToGroup(4);
for(let i=3;i<10;i++){await choose('clockType',i);assert(await get('#group4 [data-custom]').isVisible())}
await choose('clockType',1);assert(await get('#group4 .analog').isVisible());
await choose('clockType',2);await choose('font',1);await choose('uiFont',4);await field('seconds').check();await shot('fonts');
await scrollToGroup(0);for(const i of [2,3,4,5,6,7,8])await choose('theme',i);await click('back');await nav('home');await shot('amber');
assert.equal(await get('.meters.bars .meter').count(),3);assert(!(await get('.meters').textContent()).includes('GPU'));
await nav('settings');await scrollToGroup(4);await choose('uiFont',0);
await choose('theme',4);await choose('shape',2);await choose('clockType',5);await field('seconds').uncheck();await click('back');await shot('orbits');
await nav('settings');await choose('shape',3);await choose('clockType',3);await click('back');await shot('flip');await nav('settings');
assert.equal(await get('[data-k=font] option').count(),36);
for(const [mode,shape,theme,name] of [[6,5,11,'duet'],[7,6,9,'rail'],[8,7,1,'digits'],[9,8,8,'sun']]){
 await choose('shape',shape);await choose('clockType',mode);await choose('theme',theme);
 await click('back');await shot(name);await nav('settings');
}
for(const [theme,fx] of [[1,'glow'],[2,'glass'],[8,'steps'],[0,'smooth']]){
 await choose('theme',theme);await foot('up');
 assert.equal(await get('#island').getAttribute('data-fx'),fx);
 await shot('fx-'+fx);
}
await wait(1500);
const fx=kind=>get('[data-effect="'+kind+'"]');
await scrollToGroup(6);
for(const id of ['smooth','glow','steps','glass','wave','spring','comet','shutter','echo','prism','still']){
 await fx('layout').selectOption(id);
 assert.equal(await get('#island').getAttribute('data-fx'),id);
}
await fx('layout').selectOption('comet');await fx('volume').selectOption('wave');await fx('mute').selectOption('echo');
await fx('duration').press('Home');await wait(1700);await shot('motion');
await choose('profileTheme',1);assert.equal(await fx('volume').inputValue(),'auto');
await fx('volume').selectOption('prism');await choose('profileTheme',0);
assert.equal(await fx('volume').inputValue(),'wave');assert.equal(await fx('duration').inputValue(),'600');
await click('demo-mute');assert.equal(await get('#island').getAttribute('data-fx'),'echo');
await wait(950);await choose('clockType',0);await field('seconds').uncheck();
await p.setViewportSize({width:390,height:660});await wait(650);
assert(await get('#island').evaluate(el=>el.offsetWidth<=innerWidth));await click('back');await nav('home');await wait(500);
assert(await get('#view').evaluate(el=>el.scrollWidth<=el.clientWidth+1));
for(const key of ['design','game','clock']){
 await nav(key);await wait(520);
 for(const q of ['nav','#view'])assert(await get(q).evaluate(el=>el.scrollWidth<=el.clientWidth+1),key+' '+q);
}
await p.reload();await nav('settings');assert.equal(await fx('volume').inputValue(),'wave');
await click('resetMotion');assert.equal(await fx('volume').inputValue(),'auto');
await choose('profileTheme',1);assert.equal(await fx('volume').inputValue(),'prism');
assert.deepEqual(errors,[]);console.log('PASS');
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
