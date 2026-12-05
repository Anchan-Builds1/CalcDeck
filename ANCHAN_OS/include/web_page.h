#pragma once
#include <Arduino.h>

// The page the phone/laptop opens (http://192.168.4.1). Served from flash by remote.cpp.
//
// Protocol (kept tiny on purpose):
//   GET /s?k=<buttons>&v=<lastVersion>   k = bit mask of held buttons
//                                         (1 UP, 2 DOWN, 4 LEFT, 8 RIGHT, 16 A, 32 B)
//        -> 204 if nothing changed, else 200 with 4 bytes version (LE) + 1024 bytes SSD1306 frame
//   GET /t?e=<unix seconds>               sets the device clock from the browser
static const char kPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#0b0d10">
<title>ANCHAN OS</title>
<style>
:root{color-scheme:dark}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;-webkit-user-select:none;user-select:none}
html,body{margin:0;height:100%;background:#0b0d10;color:#8fa3b8;font:14px system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;overscroll-behavior:none}
body{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:18px;padding:12px;touch-action:none}
.dev{background:linear-gradient(#1b2028,#12151a);border:1px solid #29303a;border-radius:18px;padding:14px;box-shadow:0 12px 34px #0009}
canvas{display:block;width:min(92vw,calc(44vh*2),720px);aspect-ratio:2/1;height:auto;image-rendering:pixelated;background:#000;border:2px solid #000;border-radius:6px}
.name{display:flex;justify-content:space-between;align-items:center;margin:0 2px 10px;font-weight:700;letter-spacing:.14em;font-size:12px;color:#9db3c9}
#dot{width:9px;height:9px;border-radius:50%;background:#c0392b;display:inline-block;margin-right:7px}
#dot.ok{background:#2ecc71}
.pad{display:flex;gap:min(14vw,90px);align-items:center;justify-content:center}
.dpad{display:grid;grid-template:repeat(3,56px)/repeat(3,56px);gap:4px}
.dpad .u{grid-area:1/2}.dpad .l{grid-area:2/1}.dpad .r{grid-area:2/3}.dpad .d{grid-area:3/2}
.ab{display:flex;gap:16px;transform:rotate(-14deg)}
button{font:700 18px system-ui,sans-serif;color:#b8c7d8;background:#1c222b;border:1px solid #303846;border-radius:12px;box-shadow:0 4px 0 #0a0d11;padding:0}
button.on{transform:translateY(3px);box-shadow:0 1px 0 #0a0d11;background:#2a3442;color:#fff}
.ab button{width:66px;height:66px;border-radius:50%}
.hint{font-size:12px;opacity:.65;text-align:center;line-height:1.6}
@media (max-height:560px){.pad{display:none}.hint{display:none}canvas{width:min(80vw,calc(80vh*2))}}
</style></head><body>
<div class="dev">
  <div class="name"><span>ANCHAN OS</span><span><i id="dot"></i><span id="st">connecting...</span></span></div>
  <canvas id="s" width="128" height="64"></canvas>
</div>
<div class="pad">
  <div class="dpad">
    <button class="u" data-k="1">&#9650;</button><button class="l" data-k="4">&#9664;</button>
    <button class="r" data-k="8">&#9654;</button><button class="d" data-k="2">&#9660;</button>
  </div>
  <div class="ab"><button data-k="32">B</button><button data-k="16">A</button></div>
</div>
<div class="hint">Keyboard: arrows or WASD = D-pad &middot; Z / Enter / Space = A &middot; X / Esc / Backspace = B</div>
<script>
(function(){
"use strict";
var cv=document.getElementById("s"),cx=cv.getContext("2d"),img=cx.createImageData(128,64);
var dot=document.getElementById("dot"),st=document.getElementById("st");
var mask=0,ver=-1,ok=false,synced=false,wake=null,down={},timer={};
function kick(){if(wake){var w=wake;wake=null;w();}}
function nap(ms){return new Promise(function(r){wake=r;setTimeout(r,ms);});}
function press(b){clearTimeout(timer[b]);timer[b]=0;if(!(mask&b)){mask|=b;down[b]=performance.now();kick();}}
function release(b){
  if(!(mask&b)||timer[b])return;
  var held=performance.now()-(down[b]||0);
  function go(){mask&=~b;timer[b]=0;kick();}
  // keep the button down at least 80 ms so the device's 25 ms debounce always sees it
  if(held<80)timer[b]=setTimeout(go,80-held);else go();
}
function releaseAll(){[1,2,4,8,16,32].forEach(release);}
// SSD1306 page format: byte = 8 vertical pixels (LSB on top), 128 bytes per page
function draw(b,o){
  var d=img.data;
  for(var p=0;p<8;p++)for(var x=0;x<128;x++){
    var v=b[o+p*128+x];
    for(var k=0;k<8;k++){
      var i=((p*8+k)*128+x)*4,on=(v>>k)&1;
      d[i]=on?200:0;d[i+1]=on?235:0;d[i+2]=on?255:0;d[i+3]=255;
    }
  }
  cx.putImageData(img,0,0);
}
function setOk(v){if(v!==ok){ok=v;dot.className=v?"ok":"";st.textContent=v?"connected":"reconnecting...";}}
async function loop(){
  for(;;){
    var gap=12;                                   // ms between polls: quick while the screen is changing...
    try{
      var r=await fetch("/s?k="+mask+"&v="+ver,{cache:"no-store"});
      if(r.status===204)gap=40;                   // ...relaxed (~20/s) when nothing changed
      if(r.status===200){
        var a=new Uint8Array(await r.arrayBuffer());
        if(a.length>=1028){ver=new DataView(a.buffer).getUint32(0,true);draw(a,4);}
      }
      setOk(r.status===200||r.status===204);
      if(ok&&!synced){synced=true;fetch("/t?e="+Math.floor(Date.now()/1000)).catch(function(){});}
    }catch(e){setOk(false);await nap(600);}
    await nap(ok?gap:600);
  }
}
var buttons=document.querySelectorAll("button[data-k]");
for(var i=0;i<buttons.length;i++)(function(el){
  var b=+el.getAttribute("data-k");
  el.addEventListener("pointerdown",function(e){e.preventDefault();press(b);el.classList.add("on");
    if(el.setPointerCapture){try{el.setPointerCapture(e.pointerId);}catch(x){}}});
  ["pointerup","pointercancel","lostpointercapture"].forEach(function(t){
    el.addEventListener(t,function(e){e.preventDefault();release(b);el.classList.remove("on");});});
})(buttons[i]);
var KM={ArrowUp:1,w:1,W:1,ArrowDown:2,s:2,S:2,ArrowLeft:4,a:4,A:4,ArrowRight:8,d:8,D:8,
        z:16,Z:16,Enter:16," ":16,x:32,X:32,Escape:32,Backspace:32};
window.addEventListener("keydown",function(e){var b=KM[e.key];if(b){e.preventDefault();if(!e.repeat)press(b);}});
window.addEventListener("keyup",function(e){var b=KM[e.key];if(b){e.preventDefault();release(b);}});
window.addEventListener("blur",releaseAll);
document.addEventListener("visibilitychange",function(){if(document.hidden)releaseAll();});
document.addEventListener("contextmenu",function(e){e.preventDefault();});
loop();
})();
</script></body></html>)HTML";
