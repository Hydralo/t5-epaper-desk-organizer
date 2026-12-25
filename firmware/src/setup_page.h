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
.two[hidden]{display:none}
.two label{margin:0}
small{display:block;color:var(--soft);font-size:15px;margin-top:4px}
button{background:var(--ink);color:var(--paper);border:0;font-weight:700;margin-top:32px;min-height:52px}
button.plain{background:none;color:inherit;border:1px solid var(--line);font-weight:400;min-height:46px;margin-top:12px}
progress{width:100%;height:16px;margin-top:16px;accent-color:var(--ink)}
ol{margin:12px 0 0;padding-left:24px}
li{margin-top:8px}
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
<fieldset><legend>Home Assistant</legend>
<small>Optional. It adds the calendar, the printer and mail.</small>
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
// The first time, guess the city from the time zone of the phone.
if(!ssid.value&&!weather.value&&/^(?!Etc).+\//.test(phone))weather.value=phone.split('/').pop().replace(/_/g,' ')
;(city.onchange=()=>zone.value=changes(city.value||phone))()
</script>
)HTML";
