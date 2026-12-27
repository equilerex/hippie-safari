#ifndef WELCOMEPAGE_H
#define WELCOMEPAGE_H

// Opens by itself when a phone joins the Wi-Fi. Kept in the firmware and tiny: every phone
// that joins loads it, and it works without the SD card.
static const char WELCOME_PAGE[] = R"html(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hippy Safari</title><style>
body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:#1d130c;color:#f3e6c8;font:18px/1.5 Georgia,serif;text-align:center}
main{max-width:22rem;margin:1rem;padding:2rem 1.5rem;border:3px double #a3813f;background:#17382c}
h1{margin:0 0 .5rem;color:#f0c96f;font-size:2.2rem;font-weight:normal}
a{color:#f0c96f}.go{display:block;margin:1.5rem 0;padding:.9rem;background:#d6b46d;color:#1d130c;text-decoration:none}
small{color:#d8c79f}
label{display:block;margin:1rem 0}output{color:#f0c96f}
input{display:block;width:100%;height:2.5rem;margin:0;accent-color:#d6b46d}
</style></head><body><main><h1>Hippy Safari</h1>
<p>You have reached the observation post. There is no internet out here, only field notes.</p>
<a class="go" href="http://192.168.4.1/">See what the crowd listens to</a>
<div id="box" hidden>
<label>Talking speed <output></output><input type="range" id="speed" min="100" max="200" step="10"></label>
<label>Volume <output></output><input type="range" id="volume" min="15" max="100" step="5"></label>
<small id="note" role="status">Everybody at the box hears the change.</small></div>
<p><small>On this Wi-Fi you can also open it any time in your normal browser:<br><a href="http://192.168.4.1/">http://192.168.4.1</a></small></p>
<p>Once you have internet again:<br><a href="https://safari.jookoi.com/">Play it online</a> &middot; <a href="https://github.com/equilerex/hippie-safari">How it is made</a></p></main><script>
fetch('/clock?auto=1&ts='+Math.round(Date.now()/1000-new Date().getTimezoneOffset()*60),{method:'POST'}).catch(()=>{});  // Keeps the clock of the box right
const ask=(path,method)=>fetch(path,{method}).then(r=>{if(!r.ok)throw 0;return r.json()});
for(const id of ['speed','volume']){
const slider=document.getElementById(id),out=slider.previousElementSibling;let timer=0;
const label=()=>{out.textContent=id=='speed'?slider.value/100+'x':slider.value+' %'};
const show=a=>{if(timer)return;slider.value=a.percent;label()};
slider.oninput=()=>{label();clearTimeout(timer);timer=setTimeout(()=>{timer=0;
ask('/'+id+'?percent='+slider.value,'POST').then(show).catch(()=>{document.getElementById('note').textContent='Not changed. Are you still on the Wi-Fi of the box?'})},500)};
ask('/'+id,'GET').then(a=>{show(a);document.getElementById('box').hidden=false}).catch(()=>{})}
</script></body></html>)html";

#endif  // WELCOMEPAGE_H
