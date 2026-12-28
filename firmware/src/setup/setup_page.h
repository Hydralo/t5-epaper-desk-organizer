#pragma once

// The settings page. {{names}} are filled in by setup_portal.cpp. The phone has
// no internet while it is open, so everything has to be in here.
static constexpr char SETUP_PAGE[] = R"HTML(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width">
<title>Desk organizer</title>
<style>
:root{color-scheme:light dark;--ink:#111;--paper:#fff;--soft:#666;--line:#bbb}
@media(prefers-color-scheme:dark){:root{--ink:#eee;--paper:#161616;--soft:#a0a0a0;--line:#555}}
body{font:17px/1.4 system-ui,sans-serif;color:var(--ink);background:var(--paper);max-width:420px;margin:0 auto;padding:24px 20px 110px}
h1{font-size:28px;line-height:1.2;margin:0 0 8px}
h2{font-size:15px;color:var(--soft);margin:24px 0 4px}
h2+nav .row:first-child{border-top-width:1px;border-color:var(--line)}
.from{font-weight:700;margin-top:24px}
label{display:block;margin:14px 0 0}
input,select,button{font:inherit;color:inherit;background:var(--paper);width:100%;box-sizing:border-box;min-height:46px;margin-top:4px;padding:8px 12px;border:1px solid var(--line);border-radius:4px}
:focus-visible{outline:3px solid var(--ink);outline-offset:2px}
.check{display:flex;flex-direction:row-reverse;justify-content:space-between;align-items:center;gap:16px;min-height:52px;margin:0}
.check input{appearance:none;-webkit-appearance:none;flex:none;width:50px;height:30px;min-height:0;margin:0;padding:0;border:0;border-radius:15px;background:var(--line);position:relative;cursor:pointer}
.check input::after{content:"";position:absolute;top:3px;left:3px;width:24px;height:24px;border-radius:50%;background:var(--paper);transition:left .15s}
.check input:checked{background:var(--ink)}
.check input:checked::after{left:23px}
.two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
[hidden]{display:none!important}
.two label{margin:0}
small{display:block;color:var(--soft);font-size:15px;margin-top:4px}
button{background:var(--ink);color:var(--paper);border:0;font-weight:700;margin-top:32px;min-height:52px}
button.plain{background:none;color:inherit;border:1px solid var(--line);font-weight:400;min-height:46px;margin-top:12px}
progress{width:100%;height:16px;margin-top:16px;accent-color:var(--ink)}
ol{margin:12px 0 0;padding-left:24px}
li{margin-top:8px}
ul{margin:16px 0 0;padding:0;list-style:none;font-size:15px}
ul li{margin:0;padding:8px 0;border-bottom:1px solid var(--line)}
ul small{margin:0}
.row{display:flex;align-items:center;gap:12px;min-height:56px;border-bottom:1px solid var(--line);color:inherit;text-decoration:none}
.row:first-child{border-top:2px solid var(--ink)}
.row b{font-size:19px}
.row span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;text-align:right;color:var(--soft);font-size:15px}
.row::after{content:"";width:8px;height:8px;margin-right:3px;border:solid var(--soft);border-width:2px 2px 0 0;transform:rotate(45deg)}
.row.changed b::after{content:"";display:inline-block;width:8px;height:8px;margin-left:8px;border-radius:50%;background:var(--ink);vertical-align:middle}
.back{display:inline-flex;align-items:center;min-height:44px;margin:-14px 0 4px;color:inherit;text-decoration:none}
.back::before{content:"";width:9px;height:9px;margin:0 8px 0 3px;border:solid;border-width:0 0 2px 2px;transform:rotate(45deg)}
h1:focus{outline:0}
#boxes{margin-top:16px}
.news{border:2px solid var(--ink);border-radius:4px;margin:16px 0 24px;padding:16px}
.news button{margin-top:16px}
.help{font-size:15px}
.help>summary{display:flex;align-items:center;gap:8px;min-height:44px;cursor:pointer;list-style:none}
.help>summary::-webkit-details-marker{display:none}
.help>summary::before{content:"i";font:700 14px/20px Georgia,serif;width:20px;text-align:center;border:1.5px solid;border-radius:50%}
.help ol{margin:0 0 8px}
.help a{color:inherit}
.shot{display:block;width:100%;aspect-ratio:16/9;box-sizing:border-box;border:1px solid var(--line);border-radius:4px;margin-top:16px;transition:opacity .15s}
.shot.old{opacity:.4}
fieldset{border:0;margin:24px 0 0;padding:0}
legend{font-weight:700;padding:0}
.kinds{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:8px}
.kinds label{position:relative;display:grid;place-items:center;gap:4px;margin:0;padding:12px 0 8px;border:1px solid var(--line);border-radius:4px;font-size:15px;cursor:pointer}
.kinds input{position:absolute;inset:0;margin:0;min-height:0;height:100%;opacity:0;cursor:pointer}
.kinds label:has(:checked){outline:2px solid var(--ink);font-weight:700}
.kinds label:has(:focus-visible){outline:3px solid var(--ink);outline-offset:2px}
.kinds svg{width:57px;height:30px;fill:var(--soft)}
#places{display:grid;grid-template-columns:1fr 1fr;gap:0 12px}
#places .full{grid-column:1/3}
#order{margin:8px 0 0;padding:0;list-style:none;border-top:1px solid var(--line)}
#order li{display:flex;align-items:center;gap:8px;margin:0;padding:4px 0;border-bottom:1px solid var(--line)}
#order b{flex:1;font-weight:400}
#order button{width:46px;min-height:46px;margin:0;padding:0}
#order button:disabled{opacity:.3}
#moved{position:absolute;clip-path:inset(50%)}
.bar{position:fixed;left:0;right:0;bottom:0;background:var(--paper);border-top:1px solid var(--line);padding:12px 20px calc(12px + env(safe-area-inset-bottom))}
.bar button,.bar small{display:block;max-width:420px;margin:0 auto}
.bar small{margin-bottom:8px}
</style>
<div id=home>
<h1>Desk organizer</h1>
{{error}}
{{upgrade}}
<div id=list></div>
</div>
<form method=post action="/save?key={{key}}" id=settings novalidate>
<section id=front data-title="Layout" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Layout</h1>
<small>With your data. A place that has none at the moment has an example.</small>
<img class=shot id=shot alt="The main page with this layout">
<input type=hidden name=main id=main value="{{main}}">
<fieldset><legend>Main page</legend><div class=kinds id=kinds></div></fieldset>
<div id=places></div>
<small id=rule style="margin-top:12px"></small>
<input type=hidden name=pages id=pages value="{{pages}}">
<fieldset><legend>Pages</legend>
<small>The button turns them in this order, after the main page. One with nothing to show is skipped.</small>
<ol id=order></ol><span id=moved role=status></span></fieldset>
<label>Return to the main page after<select name=home_after>{{home_after}}</select></label>
</section>
<section id=look data-title="Appearance" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Appearance</h1>
<label>Language<select name=lang><option value=en>English<option value=ru{{russian}}>Русский</select></label>
<label>Clock<select name=hours><option value=24>24 hours, 16:05<option value=12{{hours12}}>12 hours, 4:05 PM</select></label>
<label class=check style="margin-top:14px"><input type=checkbox role=switch name=dark{{dark}}>Dark theme</label>
<label class=check><input type=checkbox role=switch name=rotated{{rotated}}>Upside down</label>
</section>
<section id=days data-title="Calendar" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Calendar</h1>
<label class=check><input type=checkbox role=switch name=calendar{{calendar}}>Show the calendar</label>
<small>What is on today and tomorrow.</small>
<div class=from>Where the data comes from</div>
<nav class=home></nav>
</section>
<section id=bambu data-title="Printer" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Printer</h1>
<label class=check><input type=checkbox role=switch name=printer{{printer}}>Show the printer</label>
<small>How far the print is and what is on the spools of a Bambu Lab printer.</small>
<div class=from>Where the data comes from</div>
<nav class=home></nav>
</section>
<section id=letters data-title="Mail" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Mail</h1>
<label class=check><input type=checkbox role=switch name=mail{{mail}} onclick="posting.hidden=!this.checked">Show mail</label>
<div id=posting>
<small>How many messages are unread, who wrote and about what. They stay unread. Mailboxes that are set up in Home Assistant appear by themselves.</small>
<nav id=boxes></nav>
<button type=button class=plain id=add>Add a mailbox</button>
<div id=mailing hidden>
<label>Look for mail every<select name=mail_every>{{mail_every}}</select></label>
<small>On a cable: every 5 minutes.</small>
<label class=check style="margin-top:10px"><input type=checkbox role=switch name=mail_titles{{mail_titles}}>Show senders and subjects</label>
<label class=check id=quiet hidden><input type=checkbox role=switch name=mail_quiet{{mail_quiet}}>Hide promotions and social mail in Gmail</label>
</div>
</div>
</section>
<section id=sky data-title="Weather" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Weather</h1>
<label class=check><input type=checkbox role=switch name=show_weather{{show_weather}} onclick="placing.hidden=!this.checked">Show the weather</label>
<div id=placing>
<label>City or ZIP code<input name=weather id=weather autocorrect=off maxlength=60 placeholder="Portland, Maine" value="{{weather}}"></label>
<small>If there are several, add the state or the country. The forecast comes from Open-Meteo.com.</small>
<label>Degrees<select name=degrees><option value=C>Celsius, wind in m/s<option value=F{{fahrenheit}}>Fahrenheit, wind in mph</select></label>
</div>
</section>
<section id=usage data-title="Claude" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Claude</h1>
<label class=check><input type=checkbox role=switch name=show_claude{{show_claude}} onclick="sources()">Show the limits and sessions</label>
<small>How much of a Claude plan is used, and which sessions of Claude Code wait, work or have finished.</small>
<div id=limits>
<label>Get them from<select name=claude onchange="sources()"><option value=home>Home Assistant<option value=computer{{claude}}>A computer with Claude Code</select></label>
<nav class=home id=viahome style="margin-top:16px"></nav>
<div id=computing>
<label>Address of the computer<input name=computer autocapitalize=none autocorrect=off autocomplete=off spellcheck=false maxlength=60 placeholder="192.168.1.20" value="{{computer}}"></label>
<small>Leave it empty if both are in the same network: the board finds the computer by itself. Otherwise enter the address that the script shows, such as 192.168.1.20 or my-mac.local.</small>
</div>
<details class=help><summary>How to set up the computer</summary>
<ol><li>On a Mac with Claude Code, open <b>github.com/Hydralo/t5-epaper-desk-organizer</b> and find “Claude”.<li>Copy the command from there into Terminal.<li>It shows every step and what to do next. Save here in the meantime.</ol>
<p>It never sees your sign-in or what is said in a session, and changes no settings of Claude Code.</details>
<h2>Notifications</h2>
<label class=check><input type=checkbox role=switch name=claude_news{{claude_news}} onclick="sources()">Tell me about Claude</label>
<small id=newsfrom></small>
<div id=naming><label class=check><input type=checkbox role=switch name=claude_names{{claude_names}}>Show project names</label>
<small>Off: sessions appear without the name of their folder. By way of Home Assistant the script has to send the names, it asks about that.</small></div>
</div>
</section>
<section id=wifi data-title="Wi-Fi" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Wi-Fi</h1>
<label>Network (2.4 GHz)<input name=ssid id=ssid list=networks required autocapitalize=none autocorrect=off maxlength=32 value="{{ssid}}"></label>
<datalist id=networks>{{networks}}</datalist>
<label>Password<input name=password id=password type=password autocomplete=off maxlength=63 placeholder="{{password}}"></label>
<label class=check><input type=checkbox role=switch onclick="password.type=this.checked?'text':'password'">Show password</label>
<small>{{stored}}</small>
</section>
<section id=ha data-title="Home Assistant" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Home Assistant</h1>
<small>Optional. The calendar and the printer come from there, and the mailboxes that are set up in it.</small>
<label>Address<input name=server type=url autocapitalize=none autocorrect=off placeholder="http://192.168.1.10:8123" value="{{server}}"></label>
<label>Token<input name=token type=password autocomplete=off maxlength=1000 placeholder="{{token}}"></label>
</section>
<section id=time data-title="Time zone" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Time zone</h1>
<label>City<select name=city id=city data-saved="{{city}}"><option value="">Same as this device</select></label>
<input type=hidden name=zone id=zone value="{{zone}}">
</section>
<section id=fresh data-title="Updating data" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>Updating data</h1>
<label>Get new data every<select name=refresh>{{refresh}}</select></label>
<small>On a cable: every 5 minutes. On battery, less often makes it last longer. The clock moves every minute anyway.</small>
<label class=check style="margin-top:10px"><input type=checkbox role=switch name=night{{night}} onclick="between.hidden=!this.checked">Pause at night</label>
<div class=two id=between{{day}}><label>From<input name=from type=time value={{from}}></label><label>To<input name=to type=time value={{to}}></label></div>
</section>
<div id=mailboxes></div>
</form>
<section id=board data-title="About" hidden><a class=back href="#">Settings</a><h1 tabindex=-1>About</h1>
<small>Desk organizer {{version}}, for the LilyGO T5 4.7″ S3 V2.3.</small>
<h2>Passwords: {{safety}}</h2>
<small>{{stored}}</small>
<nav style="margin-top:16px"><a class=row href="#install"><b>Install from a file</b><span></span></a><a class=row href="#events"><b>Journal</b><span>what happened</span></a><a class=row href="#erase"><b>Erase everything</b><span></span></a></nav>
</section>
<section id=install hidden><a class=back href="#board">About</a><h1 tabindex=-1>Install from a file</h1>
<small>This is version {{version}}. The settings stay.</small>
<form method=post action="/update?key={{key}}" enctype=multipart/form-data id=upload>
<label>Firmware file, firmware.bin<input name=file type=file accept=.bin required></label>
<button class=plain id=send>Install</button>
<progress id=sent max=100 value=0 hidden></progress>
<p id=status_ role=status hidden></p>
<details class=help><summary>Nothing happens when you choose a file?</summary>
<p>The window that opens by itself after joining the Wi-Fi sometimes cannot do that. A browser can:
<ol><li>Close this window with ✕. If asked, choose “Use Without Internet”.<li>Open Safari or Chrome and type <b>{{address}}</b><li>Come back here, to “About”.</ol>
<p>A computer works too: join the same Wi-Fi and open the same address.
</details>
</form>
</section>
<section id=events hidden><a class=back href="#board">About</a><h1 tabindex=-1>Journal</h1>
<small>What happened to the board, the newest first. There are only events and numbers here, no names, addresses or passwords, so it can go into a bug report.</small>
<div class=two><button type=button class=plain id=keep>Save as a file</button><button type=button class=plain id=copy>Copy</button></div>
<ul id=lines>{{journal}}</ul>
</section>
<section id=erase hidden><a class=back href="#board">About</a><h1 tabindex=-1>Erase everything</h1>
<small>All passwords and settings go, also the journal. The board then begins with this setup again. The firmware stays.</small>
<form method=post action="/erase?key={{key}}"><button class=plain>Erase everything…</button></form>
</section>
<div class=bar id=bar hidden><small id=pending></small><button form=settings id=save>Save and restart</button><button id=done type=button>Done</button></div>
<template id=box><section class=mailbox hidden><a class=back href="#letters">Mail</a><h1 tabindex=-1></h1>
<label>Mail address<input type=email data-name=address required autocapitalize=none autocorrect=off autocomplete=off maxlength=80></label>
<label>App password<input type=password data-name=secret autocomplete=off maxlength=100></label>
<small data-hint></small>
<details class=help><summary>How to get an app password</summary><ol></ol></details>
<label>Name on the screen<input data-name=label maxlength=24 placeholder="work"></label>
<label data-server hidden>Mail server (IMAP)<input data-name=imap autocapitalize=none autocorrect=off maxlength=80 placeholder="imap.example.org"></label>
<button type=button class=plain>Remove this mailbox</button>
</section></template>
<script>
// The board knows no time zones. It gets the offset from UTC in minutes and every
// change of it for 15 years: "-300 1773039600:-240 ...".
function changes(name){
  const H=36e5,f=new Intl.DateTimeFormat('sv-SE',{timeZone:name,dateStyle:'short',timeStyle:'medium'})
  const offset=t=>(Date.parse(f.format(t).replace(' ','T')+'Z')-t)/6e4
  let t=Math.floor(Date.now()/H)*H,last=offset(t),out=''+last
  for(const end=t+15*8766*H;t<end;t+=24*H)if(offset(t+24*H)!=last){
    let u=t
    while(offset(u)==last)u+=H/4
    last=offset(u)
    out+=' '+u/1000+':'+last
  }
  return out
}
// The window that a phone opens by itself after joining cannot save files. It
// shows the page under the address of the phone's own check, or it is no Safari.
const agent=navigator.userAgent
if(location.hostname!='{{address}}'||/iPhone|iPad|Macintosh/.test(agent)&&!/Safari|Firefox/.test(agent)||/; wv\)/.test(agent)){
  keep.hidden=true
}
// The journal as text. The clipboard of the browser wants https, so it goes the old way.
const report=()=>'Desk organizer {{version}}\n'+[...lines.children].map(l=>[...l.childNodes].map(n=>n.textContent).join('  ')).join('\n')+'\n'
keep.onclick=()=>{
  const a=document.createElement('a')
  a.href=URL.createObjectURL(new Blob([report()],{type:'text/plain'}))
  a.download='desk-organizer-journal.txt'
  a.click()
}
copy.onclick=()=>{
  const t=document.createElement('textarea')
  t.value=report()
  t.readOnly=true
  t.style.cssText='position:fixed;top:0;opacity:0'
  document.body.append(t)
  t.select()
  t.setSelectionRange(0,t.value.length)
  copy.textContent=document.execCommand('copy')?'Copied':'Not possible here'
  t.remove()
  setTimeout(()=>copy.textContent='Copy',2000)
}
// Sends the file while showing how far it is.
upload.onsubmit=e=>{
  e.preventDefault()
  const x=new XMLHttpRequest(),say=t=>{status_.hidden=false;status_.textContent=t}
  const end=(t,again)=>{say(t);sent.hidden=true;send.disabled=!again}
  send.disabled=true
  sent.hidden=false
  say('Starting…')
  x.upload.onprogress=e=>{sent.value=100*e.loaded/e.total;say(e.loaded<e.total?'Sending, '+Math.floor(sent.value)+'%. Keep this page open.':'Checking the file…')}
  x.onload=()=>{
    const page=new DOMParser().parseFromString(x.responseText,'text/html')
    x.status==200?end(page.body.textContent):end(page.querySelector('[role=alert]')?.textContent||'Not updated.',true)
  }
  x.onerror=()=>end('The connection to the board broke. Look at its screen.',true)
  x.open('POST',upload.action)
  x.send(new FormData(upload))
}
// The other buttons take a moment too.
for(const f of document.forms)if(f!=upload&&f.action.search('/erase')<0)f.addEventListener('submit',e=>{if(e.defaultPrevented)return;const b=e.submitter;b.textContent='One moment…';setTimeout(()=>b.disabled=true)})
const phone=Intl.DateTimeFormat().resolvedOptions().timeZone
city.options[0].text='Same as this device: '+phone.split('/').pop().replace(/_/g,' ')
for(const z of Intl.supportedValuesOf?Intl.supportedValuesOf('timeZone'):[])city.add(new Option(z.replace(/_/g,' '),z))
if(city.dataset.saved){
  if(![...city.options].some(o=>o.value==city.dataset.saved))city.add(new Option(city.dataset.saved,city.dataset.saved))
  city.value=city.dataset.saved
}
// Mailboxes. The passwords that are saved stay on the board, only their number comes here.
const MAX={{mail_max}},servers='{{mail_domains}}'.split(' ')
const link=a=>'<a href="https://'+a+'" target=_blank>'+a+'</a>'
const HELP={gmail:['Not your Google password, but one that Google makes for this board.',
    'On a device with internet, turn on 2-Step Verification if it is off: '+link('myaccount.google.com')+', Security.',
    'Open '+link('myaccount.google.com/apppasswords')+' and sign in to this mailbox.',
    'Type any name, such as Desk organizer, and press Create.',
    'Google shows 16 letters, only once. Copy them here.',
    'If Google does not offer it: accounts of a company or a school and those with Advanced Protection cannot have one.'],
  icloud:['Not your Apple password, but one that Apple makes for this board.',
    'On a device with internet, open '+link('account.apple.com')+' and sign in.',
    'Choose Sign-In and Security, then App-Specific Passwords.',
    'Generate one, with any name, such as Desk organizer, and copy it here.'],
  other:['Most services want an app password here, not the usual one.',
    'On a device with internet, open the settings of your mail and look for “app password” under security.',
    'Some services also ask to switch on IMAP there.',
    'Make one for this board and copy it here.']}
HELP.googlemail=HELP.gmail;HELP.me=HELP.mac=HELP.icloud
const domain=a=>a.toLowerCase().split('@')[1]||''
const mails=()=>[...mailboxes.children],mailOf=d=>d.querySelector('[type=email]').value.trim()
function listMailboxes(){
  boxes.textContent=''
  mails().forEach((d,i)=>{
    d.id='mailbox'+i
    d.querySelectorAll('[data-name]').forEach(f=>f.name=f.dataset.name+i)
    boxes.append(row(d.id,d.querySelector('[data-name=label]').value||mailOf(d).split('@')[0],mailOf(d)))
  })
  add.hidden=mails().length>=MAX
  add.textContent=mails().length?'Add another mailbox':'Add a mailbox'
  mailing.hidden=!mails().length
  quiet.hidden=!mails().some(d=>/^(gmail|googlemail)\./.test(domain(mailOf(d))))
}
function mailbox(m){
  const d=box.content.firstElementChild.cloneNode(true),field=n=>d.querySelector('[data-name='+n+']')
  const [address,secret,label,imap]=['address','secret','label','imap'].map(field)
  address.value=m.address||'';label.value=m.name||'';imap.value=m.server||''
  const look=()=>{
    const at=domain(address.value),known=servers.includes(at),name=at.split('.')[0]
    const same=m.saved&&mailOf(d).toLowerCase()==m.address
    d.querySelector('h1').textContent=m.address?label.value||m.address:'New mailbox'
    d.querySelector('[data-server]').hidden=known||!at.includes('.')
    secret.placeholder=same?'saved, leave empty to keep':''
    secret.required=!same
    const no=/^(outlook|hotmail|live|msn)$/.test(name)?'Microsoft does not let such devices read mail. Add this one in Home Assistant.'
      :/^(proton|protonmail)$/.test(name)||at=='pm.me'?'Proton Mail cannot be read directly. It needs Proton Bridge, for paid plans, on a computer that is always on.':''
    address.setCustomValidity(no)
    const [hint,...steps]=HELP[name]||HELP.other,help=d.querySelector('.help')
    d.querySelector('[data-hint]').textContent=no||(same?'':hint)
    help.hidden=!!no||!at.includes('.')
    help.querySelector('ol').innerHTML=steps.map(t=>'<li>'+t).join('')
    listMailboxes()
  }
  d.addEventListener('input',look)
  d.querySelector('button').onclick=()=>{d.remove();listMailboxes();location.hash='letters'}
  mailboxes.append(d)
  look()
  return d
}
// The list shows what each section is set to. Everything else is a screen of its own,
// named by what follows # in the address, so that the back button works too.
function row(id,title,value,changed){
  const a=document.createElement('a'),b=document.createElement('b'),v=document.createElement('span')
  a.href='#'+id;a.className='row'+(changed?' changed':'');b.textContent=title;v.textContent=value
  a.append(b,v)
  return a
}
const f=settings.elements,chosen=n=>f[n].selectedOptions[0].text
const viaHome=()=>f.server.value?'on':'needs Home Assistant',address=()=>f.server.value.replace('http://','')
const VALUES={
  front:()=>KINDS.find(k=>k[0]==kind)[1],
  look:()=>[chosen('lang'),f.dark.checked?'dark':'light',f.hours.value+' h'].join(', '),
  days:()=>f.calendar.checked?viaHome():'off',
  bambu:()=>f.printer.checked?viaHome():'off',
  letters:()=>!f.mail.checked?'off':mails().length?mails().length+(mails().length>1?' mailboxes':' mailbox'):f.server.value?'on':'no mailbox',
  sky:()=>f.show_weather.checked?weather.value||'no city':'off',
  usage:()=>!f.show_claude.checked?'off':f.claude.value=='home'?viaHome():'on',
  wifi:()=>ssid.value,
  ha:()=>address()||'off',
  time:()=>(city.value||phone).split('/').pop().replace(/_/g,' '),
  fresh:()=>'every '+chosen('refresh'),
  board:()=>'{{version}}'}
const GROUPS={Screen:['front','look'],Widgets:['days','bambu','letters','sky','usage'],Connections:['wifi','ha'],Device:['time','fresh','board']}
const titleOf=id=>document.getElementById(id).dataset.title
function sources(){
  limits.hidden=!f.show_claude.checked
  computing.hidden=f.claude.value!='computer'
  viahome.hidden=!computing.hidden
  naming.hidden=!f.claude_news.checked
  newsfrom.textContent='When it waits for your answer, when it has finished after more than two minutes, and when 90 % of a limit is used. On a cable within '
    +(computing.hidden?'half a minute':'seconds')+', on battery with the other data.'
}
// The main page. A layout: its key, its name, and for each place where it is in 3 x 2 cells
// (column, columns, row, rows) and what it is called. The keys are those of LAYOUT in screen.cpp.
const KINDS=[['','Automatic',[],[]],
  ['wide-halves','2 + ½ ½',[[0,2,0,2],[2,1,0,1],[2,1,1,1]],['Left, wide','Right, top','Right, bottom']],
  ['halves-wide','½ ½ + 2',[[0,1,0,1],[0,1,1,1],[1,2,0,2]],['Left, top','Left, bottom','Right, wide']],
  ['three','1 + 1 + 1',[[0,1,0,2],[1,1,0,2],[2,1,0,2]],['Left','Middle','Right']],
  ['wide-one','2 + 1',[[0,2,0,2],[2,1,0,2]],['Left, wide','Right']],
  ['whole','3',[[0,3,0,2]],['The whole width']]]
const WIDGETS={{widgets}}
let [kind,...placed]=main.value.split(' ')
if(!KINDS.some(k=>k[0]==kind))kind=''
// What is not chosen yet begins with the first widgets that are free.
for(let i=0;i<3;i++)placed[i]=placed[i]||WIDGETS.map(w=>w[0]).find(w=>!placed.includes(w))
// Who may be where: only what is switched on, and in a wide place only what has more to say there.
const fits=(key,wide)=>key=='-'||WIDGETS.some(w=>w[0]==key&&f[w[2]].checked&&(w[3]||!wide))
// What is placed, but with somebody else for those who do not fit.
function seated(){
  const wide=KINDS.find(k=>k[0]==kind)[2].map(c=>c[1]>1),out=placed.slice(0,wide.length)
  out.forEach((key,i)=>{
    if(fits(key,wide[i]))return
    const j=out.findIndex((other,j)=>j!=i&&other!='-'&&fits(other,wide[i])&&fits(key,wide[j]))
    if(j>=0)return [out[i],out[j]]=[out[j],key]
    out[i]=(WIDGETS.find(w=>fits(w[0],wide[i])&&!out.includes(w[0]))||['-'])[0]
  })
  return [out,wide]
}
kinds.innerHTML=KINDS.map(([key,name,cells])=>`<label><input type=radio name=kind value="${key}"${key==kind?' checked':''}><svg viewBox="0 0 57 30" aria-hidden=true>${
  cells.map(([x,w,y,h])=>`<rect x="${x*19+1}" y="${y*15+1}" width="${w*19-2}" height="${h*15-2}"/>`).join('')||'<text x=28.5 y=24 text-anchor=middle font-size=26 font-weight=700>A</text>'}</svg>${name}</label>`).join('')
kinds.onchange=e=>{kind=e.target.value;frontPage()}
function frontPage(){
  const names=KINDS.find(k=>k[0]==kind)[3],[now,wide]=seated()
  main.value=kind&&[kind,...now].join(' ')
  places.replaceChildren(...names.map((name,i)=>{
    const l=document.createElement('label'),s=document.createElement('select')
    if(names.length%2&&i==(kind=='halves-wide'?2:0))l.className='full'
    for(const [key,title] of [...WIDGETS.filter(w=>fits(w[0],wide[i])),['-','Nothing']])s.add(new Option(title,key))
    s.value=now[i]
    // Nobody is in two places: they change over, if the other one fits there.
    s.onchange=()=>{
      const other=s.value=='-'?-1:now.indexOf(s.value)
      if(other>=0)now[other]=fits(now[i],wide[other])?now[i]:'-'
      now[i]=s.value
      placed.splice(0,now.length,...now)
      frontPage()
      places.querySelectorAll('select')[i].focus()
    }
    l.append(name,s)
    return l
  }))
  rule.textContent=kind?'A wide place is for widgets that have more to say there. If a place has nothing to show, one of those takes the room. Every widget still has a page of its own.'
    :'Only widgets with something to show appear. The calendar comes first and takes the free room, without it the weather does. Then come the printer and Claude, and mail if something is unread.'
  picture()
}
// Those that are switched off keep their place, but are not in the list.
const usual=WIDGETS.map(w=>w[0]),sequence=pages.value.split(' ').filter(k=>usual.includes(k))
sequence.push(...usual.filter(k=>!sequence.includes(k)))
function pageList(){
  const now=sequence.filter(k=>fits(k))
  pages.value=sequence.join()==usual.join()?'':sequence.join(' ')
  order.replaceChildren(...now.map((key,i)=>{
    const l=document.createElement('li'),b=document.createElement('b'),name=WIDGETS.find(w=>w[0]==key)[1]
    b.textContent=name
    l.append(b,...[[-1,'↑','up'],[1,'↓','down']].map(([step,sign,way])=>{
      const m=document.createElement('button'),other=now[i+step]
      m.type='button'
      m.className='plain'
      m.textContent=sign
      m.setAttribute('aria-label',`Move ${name} ${way}`)
      m.disabled=!other
      m.onclick=()=>{
        const from=sequence.indexOf(key),to=sequence.indexOf(other)
        ;[sequence[from],sequence[to]]=[other,key]
        pageList()
        // The same button again, for the next step. At the end only the other one is left.
        const both=[...order.children[i+step].querySelectorAll('button')]
        ;(both[step>0?1:0].disabled?both[step>0?0:1]:both[step>0?1:0]).focus()
        moved.textContent=`${name} is number ${i+step+1} of ${now.length}`
      }
      return m
    }))
    return l
  }))
}
pageList()
// Drawn by the board. One at a time, it cannot do more.
let asked='',busy=false
function picture(){
  if(location.hash!='#front')return
  const url='/picture?main='+encodeURIComponent(main.value)+'&lang='+f.lang.value+'&hours='+f.hours.value+(f.dark.checked?'&dark':'')
    +WIDGETS.filter(w=>f[w[2]].checked).map(w=>'&'+w[2]).join('')
  if(busy||url==asked)return
  asked=url
  busy=true
  shot.classList.add('old')
  shot.src=url
}
shot.onload=shot.onerror=()=>{busy=false;shot.classList.remove('old');picture()}
// Fields as text, to see what has changed. The rules of the time zone move on by themselves.
const read=id=>[...document.querySelectorAll('#'+id+' [name]'+(id=='letters'?',#mailboxes [name]':''))]
  .filter(e=>e!=zone&&e.type!='radio').map(e=>e.name+'='+(e.type=='checkbox'?e.checked:e.value)).join('\n')
const offset=z=>z.split(' ').reduce((now,part)=>{const [from,to]=part.split(':');return to===undefined?+from:from*1e3<=Date.now()?+to:now},0)
const before={},savedZone=zone.value
const changed=id=>id!='board'&&(read(id)!=before[id]||id=='time'&&!!savedZone&&offset(savedZone)!=offset(zone.value))
function show(){
  const at=document.getElementById(location.hash.slice(1)),screen=at&&at.matches('section')?at:null
  // A mailbox that was only opened leaves nothing behind.
  mails().forEach(d=>{if(d!=screen&&![...d.querySelectorAll('input')].some(e=>e.value))d.remove()})
  listMailboxes()
  document.querySelectorAll('section').forEach(e=>e.hidden=e!=screen)
  home.hidden=!!screen
  const names=Object.keys(VALUES).filter(changed),wrong=!!document.querySelector('[role=alert]')
  list.replaceChildren(...Object.entries(GROUPS).flatMap(([title,ids])=>{
    const h=document.createElement('h2'),n=document.createElement('nav')
    h.textContent=title
    n.append(...ids.map(id=>row(id,titleOf(id),VALUES[id](),names.includes(id))))
    return [h,n]
  }))
  document.querySelectorAll('.home').forEach(n=>n.replaceChildren(row('ha',titleOf('ha'),address()||'not connected')))
  done.hidden=!screen
  save.hidden=pending.hidden=!!screen
  pending.textContent=names.length?'Not saved yet: '+names.map(titleOf).join(', '):'Not saved yet'
  bar.hidden=screen?[board,install,events,erase].includes(screen):!names.length&&!wrong
  return screen
}
onhashchange=e=>{
  // Home Assistant can be opened from a widget too, and leads back there.
  const from=document.getElementById(new URL(e.oldURL).hash.slice(1)),back=ha.querySelector('.back')
  if(location.hash=='#ha'){
    const widget=from&&from.querySelector('.home')?from:null
    back.href='#'+(widget?widget.id:'')
    back.textContent=widget?titleOf(widget.id):'Settings'
  }
  const screen=show();if(screen==front){frontPage();pageList()}scrollTo(0,0);if(screen)screen.querySelector('h1').focus()}
// Says what is wrong in `where`, on the screen where it is.
function wrongIn(where){
  const bad=[...where.querySelectorAll('input,select')].find(e=>!e.checkValidity())
  if(!bad)return false
  history.replaceState(0,'','#'+bad.closest('section').id)
  show()
  bad.reportValidity()
  return true
}
done.onclick=()=>{
  const screen=document.querySelector('section:not([hidden])')
  if(!wrongIn(screen))location.hash=screen.querySelector('.back').hash
}
settings.addEventListener('submit',e=>{if(wrongIn(settings))e.preventDefault()},true)
settings.addEventListener('keydown',e=>{if(e.key=='Enter'&&e.target.matches('input')){e.preventDefault();done.click()}})
for(const m of {{mailboxes}})mailbox(m)
// The address of the computer as the board wants it: no http://, no page and no
// usual port, whatever was pasted. Some keyboards have only a comma.
const tidy=v=>{
  v=v.trim().toLowerCase().replace(/^https?:\/\//,'').replace(/\/.*/,'').replace(/:8765$/,'')
  return /^[\d.,]+$/.test(v)?v.replace(/,/g,'.'):v
}
const isAddress=v=>{
  const [host,port,...more]=v.split(':')
  if(more.length||port!==undefined&&!(/^\d{1,5}$/.test(port)&&port>0&&port<65536))return false
  if(/^[\d.]+$/.test(host))return /^(\d{1,3}\.){3}\d{1,3}$/.test(host)&&host.split('.').every(n=>n<256)
  return /^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)*$/.test(host)
}
function checkComputer(){
  const v=tidy(f.computer.value)
  f.computer.setCustomValidity(!v||f.claude.value!='computer'||isAddress(v)?'':'This is not an address. It looks like 192.168.1.20 or my-mac.local')
}
f.computer.oninput=checkComputer
f.computer.onchange=()=>{f.computer.value=tidy(f.computer.value);checkComputer();f.computer.reportValidity()}
f.claude.addEventListener('change',checkComputer)
checkComputer()
// Without Home Assistant only a computer can know the limits, once it is set up.
if(!f.server.value&&f.claude.value=='home'){f.claude.value='computer';f.show_claude.checked=false}
frontPage()
sources()
placing.hidden=!f.show_weather.checked
posting.hidden=!f.mail.checked
for(const id in VALUES)before[id]=read(id)
add.onclick=()=>location.hash=mailbox({}).id
// The first time, guess the city from the time zone of the phone.
if(!ssid.value&&!weather.value&&/^(?!Etc).+\//.test(phone))weather.value=phone.split('/').pop().replace(/_/g,' ')
;(city.onchange=()=>zone.value=changes(city.value||phone))()
if(!ssid.value&&!location.hash)location.hash='wifi'
show()
</script>
)HTML";
