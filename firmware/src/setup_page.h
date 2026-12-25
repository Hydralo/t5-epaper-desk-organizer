#pragma once

// The settings page. {{names}} are filled in by setup_portal.cpp. The phone has
// no internet while it is open, so everything has to be in here.
static constexpr char SETUP_PAGE[] = R"HTML(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width">
<title>Desk organizer</title>
<style>
:root{color-scheme:light dark;--ink:#111;--paper:#fff;--soft:#666;--line:#bbb}
@media(prefers-color-scheme:dark){:root{--ink:#eee;--paper:#161616;--soft:#a0a0a0;--line:#555}}
body{font:17px/1.4 system-ui,sans-serif;color:var(--ink);background:var(--paper);max-width:420px;margin:0 auto;padding:24px 20px 40px}
h1{font-size:28px;line-height:1.2;margin:0 0 8px}
fieldset{border:0;border-top:2px solid var(--ink);margin:32px 0 0;padding:0;min-width:0}
legend{float:left;width:100%;font-weight:700;font-size:20px;line-height:1.3;padding:12px 0 6px}   /* below the line, not on it */
legend+*{clear:both}
label{display:block;margin:14px 0 0}
input,select,button{font:inherit;color:inherit;background:var(--paper);width:100%;box-sizing:border-box;min-height:46px;margin-top:4px;padding:8px 12px;border:1px solid var(--line);border-radius:4px}
:focus-visible{outline:3px solid var(--ink);outline-offset:2px}
.check{display:flex;align-items:center;gap:12px;min-height:44px;margin:0}
.check input{width:22px;height:22px;min-height:0;margin:0;accent-color:var(--ink)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
[hidden]{display:none!important}
.two label{margin:0}
small{display:block;color:var(--soft);font-size:15px;margin-top:4px}
button{background:var(--ink);color:var(--paper);border:0;font-weight:700;margin-top:32px;min-height:52px}
button.plain{background:none;color:inherit;border:1px solid var(--line);font-weight:400;min-height:46px;margin-top:12px}
progress{width:100%;height:16px;margin-top:16px;accent-color:var(--ink)}
ol{margin:12px 0 0;padding-left:24px}
li{margin-top:8px}
details{border:1px solid var(--line);border-radius:4px;margin-top:12px;padding:0 12px}
details[open]{padding-bottom:12px}
summary{display:flex;align-items:center;gap:12px;min-height:46px;cursor:pointer;list-style:none}
summary::-webkit-details-marker{display:none}
summary span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
summary::after{content:"Edit";color:var(--soft);font-size:15px}
details[open] summary::after{content:"Close"}
details label:first-of-type{margin-top:4px}
.last{border-top:1px solid var(--line);margin-top:8px;padding-top:8px}
</style>
<h1>Desk organizer</h1>
{{error}}
{{upgrade}}
<form method=post action=/save>
<fieldset><legend>Wi-Fi</legend>
<label>Network (2.4 GHz)<input name=ssid id=ssid list=networks required autocapitalize=none autocorrect=off maxlength=32 value="{{ssid}}"></label>
<datalist id=networks>{{networks}}</datalist>
<label>Password<input name=password id=password type=password autocomplete=off maxlength=63 placeholder="{{password}}"></label>
<label class=check><input type=checkbox onclick="password.type=this.checked?'text':'password'">Show password</label>
</fieldset>
<fieldset><legend>Weather</legend>
<label>City or ZIP code<input name=weather id=weather autocorrect=off maxlength=60 placeholder="Portland, Maine" value="{{weather}}"></label>
<small>If there are several, add the state or the country. Leave it empty for no weather. The forecast comes from Open-Meteo.com.</small>
<label>Degrees<select name=degrees><option value=C>Celsius, wind in m/s<option value=F{{fahrenheit}}>Fahrenheit, wind in mph</select></label>
</fieldset>
<fieldset><legend>Mail</legend>
<small>Optional. The screen shows how many messages are unread, who wrote and about what. They stay unread.</small>
<div id=boxes></div>
<button type=button class=plain id=add>Add a mailbox</button>
<div id=mailing hidden>
<label>Look for mail every<select name=mail_every>{{mail_every}}</select></label>
<label class=check style="margin-top:10px"><input type=checkbox name=mail_titles{{mail_titles}}>Show senders and subjects</label>
<label class=check id=primary hidden><input type=checkbox name=mail_primary{{mail_primary}}>Gmail: only the Primary tab</label>
</div>
</fieldset>
<template id=box><details>
<summary><span></span></summary>
<label>Mail address<input type=email data-name=address required autocapitalize=none autocorrect=off autocomplete=off maxlength=80></label>
<label>App password<input type=password data-name=secret autocomplete=off maxlength=100></label>
<small data-hint></small>
<label>Name on the screen<input data-name=label maxlength=24 placeholder="work"></label>
<label data-server hidden>Mail server (IMAP)<input data-name=imap autocapitalize=none autocorrect=off maxlength=80 placeholder="imap.example.org"></label>
<button type=button class=plain>Remove this mailbox</button>
</details></template>
<fieldset><legend>Home Assistant</legend>
<small>Optional. It adds the calendar, the printer and the mailboxes that are set up there.</small>
<label>Address<input name=server type=url autocapitalize=none autocorrect=off placeholder="http://192.168.1.10:8123" value="{{server}}"></label>
<label>Token<input name=token type=password autocomplete=off maxlength=1000 placeholder="{{token}}"></label>
</fieldset>
<fieldset><legend>Time</legend>
<label>Time zone<select name=city id=city data-saved="{{city}}"><option value="">Same as this device</select></label>
<input type=hidden name=zone id=zone value="{{zone}}">
<label>Clock<select name=hours><option value=24>24 hours, 16:05<option value=12{{hours12}}>12 hours, 4:05 PM</select></label>
</fieldset>
<fieldset><legend>Updates</legend>
<label>Get new data every<select name=refresh>{{refresh}}</select></label>
<small>Less often saves the battery. The clock moves every minute anyway.</small>
<label class=check style="margin-top:10px"><input type=checkbox name=night{{night}} onclick="between.hidden=!this.checked">No updates at night</label>
<div class=two id=between{{day}}><label>From<input name=from type=time value={{from}}></label><label>To<input name=to type=time value={{to}}></label></div>
</fieldset>
<fieldset><legend>Screen</legend>
<label>Language<select name=lang><option value=en>English<option value=ru{{russian}}>Русский</select></label>
<label>Colors<select name=theme><option value=light>Black on white<option value=dark{{dark}}>White on black</select></label>
<div style="margin-top:14px">Blocks. Empty ones hide by themselves.</div>
<label class=check><input type=checkbox name=calendar{{calendar}}>Calendar</label>
<label class=check><input type=checkbox name=printer{{printer}}>Printer</label>
<label class=check><input type=checkbox name=mail{{mail}}>Mail</label>
<label class="check last"><input type=checkbox name=rotated{{rotated}}>Turn the picture upside down</label>
</fieldset>
<button>Save and restart</button>
<small>Passwords and the token are stored encrypted. The key for that is written into the chip once, the first time you save, and stays there for good. It does not get in the way of other firmware.</small>
</form>
<form method=post action=/update enctype=multipart/form-data id=upload>
<fieldset><legend>Update from a file</legend>
<small>Version {{version}}. The settings stay.</small>
<div id=file>
<label>Firmware file, firmware.bin<input name=file type=file accept=.bin required></label>
<button class=plain id=send>Install</button>
<progress id=sent max=100 value=0 hidden></progress>
<p id=status_ role=status hidden></p>
</div>
<div id=elsewhere hidden>
<p>This Wi-Fi window cannot choose files. A browser can:
<ol><li>Close this window with ✕. If asked, choose “Use Without Internet”.<li>Open Safari or Chrome and type <b>{{address}}</b><li>Come back to “Update from a file”.</ol>
<p>A computer works too: join the same Wi-Fi and open the same address.
</div>
</fieldset>
</form>
<form method=post action=/erase><button class=plain style="margin-top:32px">Erase everything…</button></form>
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
// The window that a phone opens by itself after joining cannot choose files. It
// shows the page under the address of the phone's own check, or it is no Safari.
const agent=navigator.userAgent
if(location.hostname!='{{address}}'||/iPhone|iPad|Macintosh/.test(agent)&&!/Safari|Firefox/.test(agent)){
  file.hidden=true
  elsewhere.hidden=false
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
  x.open('POST','/update')
  x.send(new FormData(upload))
}
// The other buttons take a moment too.
for(const f of document.forms)if(f!=upload&&f.action.search('/erase')<0)f.addEventListener('submit',()=>{const b=f.querySelector('button');b.textContent='One moment…';setTimeout(()=>b.disabled=true)})
const phone=Intl.DateTimeFormat().resolvedOptions().timeZone
city.options[0].text='Same as this device: '+phone.split('/').pop().replace(/_/g,' ')
for(const z of Intl.supportedValuesOf?Intl.supportedValuesOf('timeZone'):[])city.add(new Option(z.replace(/_/g,' '),z))
if(city.dataset.saved){
  if(![...city.options].some(o=>o.value==city.dataset.saved))city.add(new Option(city.dataset.saved,city.dataset.saved))
  city.value=city.dataset.saved
}
// Mailboxes. The passwords that are saved stay on the board, only their number comes here.
const MAX={{mail_max}},servers='{{mail_domains}}'.split(' ')
const HELP={gmail:'Not your Google password. Turn on 2-Step Verification, then make an app password at myaccount.google.com/apppasswords.',
  icloud:'Not your Apple password. Make an app-specific password at account.apple.com, under Sign-In and Security.'}
HELP.googlemail=HELP.gmail;HELP.me=HELP.mac=HELP.icloud
const domain=a=>a.toLowerCase().split('@')[1]||''
function mailboxes(){
  const all=[...boxes.children]
  all.forEach((d,i)=>d.querySelectorAll('[data-name]').forEach(f=>f.name=f.dataset.name+i))
  add.hidden=all.length>=MAX
  add.textContent=all.length?'Add another mailbox':'Add a mailbox'
  mailing.hidden=!all.length
  primary.hidden=!all.some(d=>/^(gmail|googlemail)\./.test(domain(d.querySelector('[type=email]').value)))
}
function mailbox(m){
  const d=box.content.firstElementChild.cloneNode(true),field=n=>d.querySelector('[data-name='+n+']')
  const [address,secret,label,imap]=['address','secret','label','imap'].map(field)
  address.value=m.address||'';label.value=m.name||'';imap.value=m.server||''
  const look=()=>{
    const at=domain(address.value),known=servers.includes(at),name=at.split('.')[0]
    const same=m.saved&&address.value.trim().toLowerCase()==m.address
    d.querySelector('span').textContent=address.value?(label.value?label.value+', ':'')+address.value:'New mailbox'
    d.querySelector('[data-server]').hidden=known||!at.includes('.')
    secret.placeholder=same?'saved, leave empty to keep':''
    secret.required=!same
    const no=/^(outlook|hotmail|live|msn)$/.test(name)?'Microsoft does not let such devices read mail. Add this one in Home Assistant.'
      :/^(proton|protonmail)$/.test(name)||at=='pm.me'?'Proton Mail cannot be read directly. It needs Proton Bridge, for paid plans, on a computer that is always on.':''
    address.setCustomValidity(no)
    d.querySelector('[data-hint]').textContent=no||(HELP[name]||'Most services want an app password here, not the usual one. It is made in the security settings of your mail.')
      +(no||same?'':' This page has no internet: make it before joining this Wi-Fi, or on another device.')
    mailboxes()
  }
  d.addEventListener('input',look)
  // A mistake in a closed one would block saving without a word.
  d.addEventListener('invalid',()=>d.open=true,true)
  d.querySelector('button').onclick=()=>{d.remove();mailboxes()}
  d.open=!m.address
  boxes.append(d)
  look()
  return address
}
for(const m of {{mailboxes}})mailbox(m)
add.onclick=()=>mailbox({}).focus()
mailboxes()
// The first time, guess the city from the time zone of the phone.
if(!ssid.value&&!weather.value&&/^(?!Etc).+\//.test(phone))weather.value=phone.split('/').pop().replace(/_/g,' ')
;(city.onchange=()=>zone.value=changes(city.value||phone))()
</script>
)HTML";
