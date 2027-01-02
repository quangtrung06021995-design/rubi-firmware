
(function(){
var BASE=((document.currentScript&&document.currentScript.src)||"").replace(/[^\/]*$/,"");   // pictures made by this script load from where the script came from (a page opened from rubi.local only holds a small shell)
var lt=0;document.addEventListener("touchend",function(e){var n=Date.now();if(n-lt<350)e.preventDefault();lt=n},{passive:false});document.addEventListener("gesturestart",function(e){e.preventDefault()});
var views=["trang-chu","tinh-trang","cap-nhat","dieu-khien","xem-tu-xa","choi-cung","bai-hat","truyen-tranh","song-ngu","toan","tieng-anh","the-nho","cai-dat"];
var names={"trang-chu":"Trang chủ","tinh-trang":"Tình trạng","cap-nhat":"Cập nhật","dieu-khien":"Điều khiển","xem-tu-xa":"Xem Rubi","choi-cung":"Chơi cùng Rubi","bai-hat":"Bài hát","truyen-tranh":"Truyện tranh","song-ngu":"Học song ngữ","toan":"Toán lớp 1","tieng-anh":"Tiếng Anh","the-nho":"Quản lý thẻ nhớ","cai-dat":"Cài đặt"};
var $=function(i){return document.getElementById(i)},tt;
function toast(m){var t=$("toast");t.textContent=m;t.classList.add("on");clearTimeout(tt);tt=setTimeout(function(){t.classList.remove("on")},1600)}
var LIVE=location.protocol==="http:"&&!/vercel\.app$/.test(location.hostname),M=LIVE?"":" (mẫu)";
var TK="";try{TK=localStorage.getItem("rubi_t")||""}catch(e){}
function api(p){return fetch(location.origin+p+(TK?(p.indexOf("?")<0?"?":"&")+"t="+encodeURIComponent(TK):""),{cache:"no-store"}).then(function(r){return r.json()}).then(function(j){if(j&&j.err==="pin")askPin();return j})}
function askPin(){var b=$("pinbox");if(!b||!b.hidden)return;stopAll();b.hidden=false;$("pinmsg").textContent="Nhập mã PIN để điều khiển Rubi";$("pinin").value="";setTimeout(function(){$("pinin").focus()},50)}
function tryPin(){var v=$("pinin").value.trim();if(!v)return;
 fetch(location.origin+"/api/login?pin="+encodeURIComponent(v),{cache:"no-store"}).then(function(r){return r.json()}).then(function(j){
  if(j.ok){TK=j.t||"";try{localStorage.setItem("rubi_t",TK)}catch(e){}$("pinbox").hidden=true;toast("Đã mở khóa");api("/api/status").then(function(s){if(s.ver)toast("Đã nối Rubi · bản "+s.ver)})}
  else if(j.wait){$("pinmsg").textContent="Sai nhiều lần. Thử lại sau "+j.wait+" giây"}
  else{$("pinmsg").textContent="Sai mã"+(j.left?" (còn "+j.left+" lần)":"");$("pinin").value=""}
 }).catch(function(){$("pinmsg").textContent="Không gọi được Rubi"})}
var pingT=null,pl=0,pr=0;
var lastSend=0;
function drive(l,r){var was=pl||pr;pl=l;pr=r;if(!LIVE)return;
 if(!l&&!r){if(was||pingT)stopAll();return}
 var n=Date.now();if(n-lastSend>=70){lastSend=n;api("/api/drive?l="+l+"&r="+r).catch(function(){})}   // at most ~14 commands a second while the stick moves; the timer below repeats the latest one
 if(!pingT)pingT=setInterval(function(){lastSend=Date.now();api("/api/drive?l="+pl+"&r="+pr).catch(function(){})},150)}
// Round stick (like a toy RC car): x,y in -1..1 inside the circle -> [left,right] wheel percent.
// Small dead zone in the middle; any push above it already starts the motors at minp (the wheels do not turn below ~22%) and the
// distance from the centre raises the speed up to maxp; the direction gives the steering (tank mix, the faster wheel always gets the full speed).
function stickMix(x,y,maxp,minp){var m=Math.hypot(x,y);if(m<.15)return[0,0];if(m>1)m=1;
 var sp=minp+(maxp-minp)*((m-.15)/.85),l=y+x*.8,r=y-x*.8,mx=Math.max(Math.abs(l),Math.abs(r));l=l/mx*sp;r=r/mx*sp;
 function wheel(v){var a=Math.abs(v);if(a<minp*.6)return 0;return Math.round(v<0?-Math.max(a,minp):Math.max(a,minp))}
 return[wheel(l),wheel(r)]}
function stopAll(){pl=pr=0;clearInterval(pingT);pingT=null;if(LIVE)api("/api/stop").catch(function(){toast("Không gọi được Rubi")})}
function pulse(l,r,ms){drive(l,r);setTimeout(stopAll,ms)}
function mdBtn(){return document.querySelector('#game .act[data-g="Nhảy theo nhạc"]')}
function mdOff(){if(LIVE)api("/api/musicdance?on=0").catch(function(){});var b=mdBtn();if(b)b.classList.remove("on")}
function mdSync(){var b=mdBtn();if(b&&ST&&ST.nn!=null)b.classList.toggle("on",!!ST.nn)}
function show(){var h=(location.hash||"#trang-chu").slice(1);if(views.indexOf(h)<0)h="trang-chu";
 views.forEach(function(v){$("v-"+v).classList.toggle("on",v===h)});
 document.querySelectorAll(".drawer a").forEach(function(a){a.classList.toggle("on",a.dataset.v===h)});
 $("title").textContent=names[h];document.body.dataset.v=h;document.body.classList.remove("open");window.scrollTo(0,0);if(window.__rubiRemote)window.__rubiRemote(h==="xem-tu-xa"||h==="dieu-khien",h==="dieu-khien")}
document.addEventListener("click",function(e){var t=e.target.closest&&e.target.closest("#sactest");if(t){if(!LIVE)return toast("Mở từ http://rubi.local để thử");api("/api/sactest").then(function(j){toast(j&&j.ok?"3 đèn ngực sẽ hiện vạch pin 12 giây":"Không gửi được lệnh")}).catch(function(){toast("Không gọi được Rubi")});return}});
document.addEventListener("click",function(e){var a=e.target.closest&&e.target.closest('a[href^="#"]');if(a){e.preventDefault();location.hash=a.getAttribute("href")}});
addEventListener("hashchange",show);show();
if(LIVE){if($("pinok"))$("pinok").onclick=tryPin;if($("pinin"))$("pinin").onkeydown=function(e){if(e.key==="Enter")tryPin()};
 api("/api/status").then(function(j){if(j.pin&&!j.auth)askPin();else toast("Đã nối Rubi · bản "+j.ver)}).catch(function(){toast("Chưa nối được Rubi")})}
["khoUp","khoDel"].forEach(function(i){var a=$(i);if(a)a.href=BASE+"kho.html"});   // the store page lives next to this script (a page opened from rubi.local has no copy)
$("burger").onclick=function(){document.body.classList.toggle("open")};$("scrim").onclick=function(){document.body.classList.remove("open")};
$("stop2").onclick=function(){stopAll();mdOff();$("drv").textContent="Đứng yên";toast("Đã gửi lệnh dừng"+M)};
$("estop").onclick=function(){stopAll();mdOff();$("drv").textContent="Đứng yên";toast("Đã gửi lệnh dừng"+M)};
document.querySelectorAll(".pad button").forEach(function(b){b.onclick=function(){$("drv").textContent=b.dataset.m==="Dừng"?"Đứng yên":"Đang: "+b.dataset.m+" (mẫu)"}});
$("spd").oninput=function(){$("spv").textContent=this.value};$("br").oninput=function(){$("brv").textContent=this.value};
document.querySelectorAll("#leds button").forEach(function(b,i){b.onclick=function(){document.querySelectorAll("#leds button").forEach(function(x){x.classList.remove("on")});b.classList.add("on");if(LIVE){api("/api/led?c="+i).then(function(j){toast(j&&j.ok?"Đã đổi màu đèn":"Không đổi được màu đèn")}).catch(function(){toast("Không gọi được Rubi")})}else toast("Đổi màu đèn (mẫu)")}});
var LB={"l-chest":1,"l-fl":2,"l-fr":4,"l-ant":8};
function ledMask(){var m=0;for(var k in LB)if($(k).checked)m|=LB[k];return m}
function ledSend(msg){if(!LIVE)return toast(msg+" (mẫu)");api("/api/led?m="+ledMask()).then(function(j){toast(j&&j.ok?msg:"Không gửi được lệnh đèn")}).catch(function(){toast("Không gọi được Rubi")})}
function ledSync(){if(!ST||ST.led==null)return;for(var k in LB)$(k).checked=!!(ST.led&LB[k]);est();var b=document.querySelectorAll("#leds button");if(ST.lc!=null&&b[ST.lc]){b.forEach(function(x){x.classList.remove("on")});b[ST.lc].classList.add("on")}}
document.querySelectorAll("#game .act").forEach(function(b){b.onclick=function(){
 if(LIVE){
  if(b.dataset.g==="Đi ngủ"){lenh("sleep");return}
  if(b.dataset.g==="Nhảy theo nhạc"){var want=!b.classList.contains("on");
   api("/api/musicdance?on="+(want?1:0)).then(function(j){
    if(j&&j.ok){b.classList.toggle("on",!!j.nn);$("gst").textContent=j.nn?"Rubi đang bật nhạc từ thẻ nhớ và nhảy theo (xoay tại chỗ). Bấm lại hoặc bấm Dừng để tắt. Nếu không nghe thấy nhạc: thẻ nhớ chưa có bài .wav trong thư mục rubi/music. Nhớ để robot ở chỗ rộng.":"Đã tắt nhảy theo nhạc và dừng nhạc.";toast(j.nn?"Đã bật nhảy theo nhạc":"Đã tắt nhảy theo nhạc")}
    else if(j&&j.err==="pin")toast("Pin yếu, Rubi không nhảy được");
   }).catch(function(){toast("Không gọi được Rubi")});
   return}
  if(b.dataset.g!=="Nhảy múa"){toast("Trò này chưa có trên Rubi");return}
  api("/api/dance").then(function(j){
   if(j&&j.ok){document.querySelectorAll("#game .act:not([data-g=\"Nhảy theo nhạc\"])").forEach(function(x){x.classList.remove("on")});b.classList.add("on");$("gst").textContent="Rubi đang nhảy múa (xoay tại chỗ) cho đến khi bạn bấm Dừng lại, tối đa 10 phút. Nhớ để robot ở chỗ rộng.";toast("Rubi đang nhảy múa")}
   else if(j&&j.err==="pin")toast("Pin yếu, Rubi không nhảy được");
  }).catch(function(){toast("Không gọi được Rubi")});
  return}
 document.querySelectorAll("#game .act").forEach(function(x){x.classList.remove("on")});b.classList.add("on");$("gst").textContent="Đang chơi: "+b.dataset.g+" (mẫu)";$("state").textContent=b.dataset.g}});
if($("gstop"))$("gstop").onclick=function(){stopAll();mdOff();if(LIVE)api("/api/lenh?c=huy").catch(function(){});document.querySelectorAll("#game .act").forEach(function(x){x.classList.remove("on")});$("gst").textContent="Đã dừng. Nhảy theo nhạc cũng đã tắt.";toast("Đã gửi lệnh dừng"+M)};
var LC={"l-chest":3,"l-fl":6,"l-fr":6,"l-ant":2};
function est(){var n=0;for(var k in LC)if($(k).checked)n+=LC[k];var ma=Math.round(n*60*($("br").value/100));$("est").textContent="Đang bật "+n+"/17 đèn, khoảng "+ma+" mA"+M+".";}
document.querySelectorAll("[data-l]").forEach(function(c){c.onchange=function(){est();ledSend(c.checked?"Đã bật cụm đèn":"Đã tắt cụm đèn")}});
$("saver").onclick=function(){document.querySelectorAll("[data-l]").forEach(function(c){c.checked=false});est();ledSend("Đã tắt hết đèn")};
$("allon").onclick=function(){document.querySelectorAll("[data-l]").forEach(function(c){c.checked=true});est();ledSend("Đã bật lại đèn")};
$("br").addEventListener("input",est);est();
(function(){var joy=$("joy"),k=$("knob"),id=null;
function set(x,y){var R=joy.clientWidth/2-k.clientWidth/2;var m=Math.hypot(x,y);if(m>1){x/=m;y/=m;m=1}
 k.style.transform="translate(calc(-50% + "+(x*R)+"px),calc(-50% + "+(-y*R)+"px))";k.classList.toggle("act",m>.15);
 if(m<.15){$("drv").textContent="Đứng yên";drive(0,0);return}
 var mix=stickMix(x,y,+$("spd").value,24),sp=Math.max(Math.abs(mix[0]),Math.abs(mix[1])),t=[];
 if(LIVE)drive(mix[0],mix[1]);
 if(Math.abs(y)>.3)t.push(y>0?"Tiến":"Lùi");
 if(Math.abs(x)>.3)t.push(x>0?"rẽ phải":"rẽ trái");
 if(!t.length)t.push(Math.abs(y)>=Math.abs(x)?(y>0?"Tiến":"Lùi"):(x>0?"rẽ phải":"rẽ trái"));
 $("drv").textContent="Đang: "+t.join(", ")+" · "+sp+"%"+M}
function pos(e){var r=joy.getBoundingClientRect(),R=joy.clientWidth/2-k.clientWidth/2;set((e.clientX-r.left-r.width/2)/R,-(e.clientY-r.top-r.height/2)/R)}
joy.addEventListener("pointerdown",function(e){e.preventDefault();id=e.pointerId;joy.setPointerCapture(id);pos(e)});
joy.addEventListener("pointermove",function(e){if(e.pointerId===id)pos(e)});
function end(e){if(e.pointerId===id){id=null;set(0,0)}}
joy.addEventListener("pointerup",end);joy.addEventListener("pointercancel",end);joy.addEventListener("lostpointercapture",end);
function halt(){if(id!==null){id=null;set(0,0)}}
document.addEventListener("visibilitychange",function(){if(document.hidden)halt()});addEventListener("blur",halt);
$("rl").onclick=function(){if(LIVE)pulse(-50,50,700);$("drv").textContent="Xoay tại chỗ sang trái"+M;setTimeout(function(){$("drv").textContent="Đứng yên"},900)};
$("rr").onclick=function(){if(LIVE)pulse(50,-50,700);$("drv").textContent="Xoay tại chỗ sang phải"+M;setTimeout(function(){$("drv").textContent="Đứng yên"},900)};
$("snap").onclick=function(){toast("Đã chụp ảnh (mẫu)")};
$("camoff").onclick=function(){var s=$("screen").classList.toggle("off");this.textContent=s?"Bật camera":"Tắt camera"};
$("full").onclick=function(){var s=$("screen");if(s.requestFullscreen)s.requestFullscreen().catch(function(){toast("Không mở được toàn màn hình")});else toast("Không hỗ trợ toàn màn hình")};
})();
$("save").onclick=function(){toast("Đã lưu (mẫu)")};
var songs=["Con cò bé bé","Chú voi con ở Bản Đôn","Baby Shark","Twinkle Twinkle Little Star","Cá heo ơi","Bé học đếm số"];
$("songs").innerHTML=songs.map(function(s,i){return '<div class="item"><div class="t">'+s+'<small>'+(2+i%3)+':'+(10+i*7)+'</small></div><button class="btn" data-s="'+s+'">▶ Phát</button></div>'}).join("");
$("songs").onclick=function(e){var b=e.target.closest("button");if(b)toast("Phát: "+b.dataset.s+" (mẫu)")};
$("dkbtn").onclick=function(){var b=this,bar=$("dkbar"),i=bar.firstChild,p=0;b.disabled=true;bar.hidden=false;$("dk").textContent="Đang tải bản 1.0.2...";
 var iv=setInterval(function(){p+=8;i.style.width=Math.min(p,100)+"%";if(p>=100){clearInterval(iv);$("dk").textContent="1.0.2, đã mới nhất";bar.hidden=true;b.textContent="Mới nhất";b.className="btn ghost";document.querySelector(".alert").style.display="none";var dt=document.querySelector(".drawer .dot");if(dt)dt.style.display="none";toast("Cập nhật xong (mẫu)")}},300)};
/* ---- Toán lớp 1: icon các bài (hiện cả trên Vercel; chỉ bấm được khi mở từ rubi.local) ---- */
(function(){var c=$("c-toan");if(c)c.innerHTML='<h2>Toán lớp 1</h2><div class="toan-grid">'+[["m0","toan-10","Cộng trừ trong 10"],["m1","toan-20","Cộng trừ trong 20"],["m2","toan-100","Cộng trừ trong 100"],["m3","toan-loi-van","Toán lời văn"]].map(function(b){return '<a class="toan-o" data-c="'+b[0]+'" role="button" tabindex="0"><img alt="" src="'+BASE+'img/'+b[1]+'.webp"><span>'+b[2]+'</span></a>'}).join("")+'</div><p class="hint" id="toan-st">⭐ Sao và kết quả hôm nay hiện ở đây sau khi bé học xong một lượt.</p>'+'<p class="hint">'+(LIVE?'Bấm vào bài, Rubi sẽ mở bài đó trên màn hình. Muốn dừng, chạm màn hình Rubi.':'Đây là bản xem trước. Mở trang từ http://rubi.local (điện thoại cùng Wi-Fi với Rubi) để bấm mở bài trên Rubi.')+'</p>';})();
if(!LIVE)document.addEventListener("click",function(e){if(e.target.closest(".toan-o"))toast("Mở từ http://rubi.local để bấm mở bài trên Rubi")});
/* ---- Chế độ thật (mở từ rubi.local): số thật từ DevKit (/api/status) + bản mới nhất trên GitHub ---- */
if(LIVE){
var RAW="https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/";
var LAT={ds:"",dk:"",cam:"",c3:""},latAt=0,ST=null;
function esc(s){return String(s==null?"":s).replace(/[&<>"]/g,function(c){return{"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]})}
function man(br){return fetch(RAW+br+"/manifest.json?t="+Date.now(),{cache:"no-store"}).then(function(r){return r.json()}).then(function(j){return j&&j.version?String(j.version):""}).catch(function(){return ""})}
function loadLat(){if(Date.now()-latAt<60000)return Promise.resolve();latAt=Date.now();
 return Promise.all([man("ota"),man("ota-devkit"),man("ota-cam"),man("ota-c3zero")]).then(function(a){LAT.ds=a[0];LAT.dk=a[1];LAT.cam=a[2];LAT.c3=a[3]})}
function stat(k,v){return '<div class="stat"><span>'+k+'</span><span>'+esc(v)+'</span></div>'}
function note(t){return '<p style="color:var(--mute);font-size:13px;margin:8px 0 0">'+t+'</p>'}
function setCard(id,h,body){var c=$(id);if(c)c.innerHTML='<h2>'+h+'</h2>'+body}
function pinBtn(){return '<button class="btn" id="pinbtn" style="margin-top:8px">Nhập PIN</button>'}
function fmtKb(kb){kb=+kb||0;var s;if(kb>=1048576)s=(kb/1048576).toFixed(kb>=10485760?0:1)+" GB";else if(kb>=1024)s=(kb/1024).toFixed(kb>=10240?0:1)+" MB";else s=kb+" KB";return s.replace(".",",")}
function renderSd(s,ok){
 var big=null;
 if(!s){big=note("Chưa nối được Rubi.")}
 else if(!ok){big=note("Cần mã PIN để xem.")+pinBtn()}
 else if(!s.sd){big=note("Chưa nhận được thông tin thẻ từ bo màn hình. Bo gửi mỗi 15 giây khi đang rảnh, đợi một chút rồi thử lại. Nếu vẫn không có, bo màn hình cần cập nhật bản mới.")}
 var c1=$("csd"),c2=$("csd2");
 if(big){if(c2)c2.innerHTML='<h2>Thẻ nhớ</h2>'+big;if(c1){var a=c1.querySelector(".sdinfo");if(!a){a=document.createElement("div");a.className="sdinfo";c1.insertBefore(a,c1.querySelector("div[style]"))}a.innerHTML=big;var hn0=c1.querySelector("p.hint");if(hn0)hn0.style.display="none"}return}
 var d=s.sd,tot=d[0],fr=d[1],used=Math.max(0,tot-fr),pc=tot>0?Math.max(0,Math.min(100,Math.round(used*100/tot))):0;
 var other=Math.max(0,used-d[2]-d[4]-d[6]);
 var head='<div class="big">'+fmtKb(used).replace(/ (GB|MB|KB)$/,' <span style="font-size:16px;font-weight:500">$1</span>')+' <span style="font-size:16px;font-weight:500">/ '+fmtKb(tot)+'</span></div><div class="bar"><i style="width:'+pc+'%;background:var(--accent)"></i></div>';
 var rows=stat("Còn trống",fmtKb(fr));
 if(c2)c2.innerHTML='<h2>Thẻ nhớ</h2>'+head+rows;
 if(c1){var a2=c1.querySelector(".sdinfo");if(!a2){a2=document.createElement("div");a2.className="sdinfo";c1.insertBefore(a2,c1.querySelector("div[style]"))}
  a2.innerHTML=head+'<div style="margin-top:8px">'+stat("Bài hát",d[3]+" file, "+fmtKb(d[2]))+stat("Truyện tranh",d[5]+" truyện, "+fmtKb(d[4]))+stat("Học tập",d[7]+" file, "+fmtKb(d[6]))+stat("Khác",fmtKb(other))+stat("Còn trống",fmtKb(fr))+'</div>';
  var hn=c1.querySelector("p.hint");if(hn)hn.style.display="none"}}
function bindPin(){var b=$("pinbtn");if(b)b.onclick=askPin}
function render(){
 var s=ST,ok=s&&s.auth!==false,ver=s&&s.ver?String(s.ver):"",bad=s?null:note("Chưa nối được Rubi. Kiểm tra Wi-Fi và nguồn.");
 if(!s){setCard("cpin","Pin",bad);setCard("cnet","Mạng",bad);setCard("csen","Bánh xe",bad)}
 else if(!ok){var n=note("Cần mã PIN để xem đầy đủ.")+pinBtn();setCard("cpin","Pin",n);setCard("cnet","Mạng",n);setCard("csen","Bánh xe",n)}
 else{
  var mv=+s.bat_mv||0;
  if(mv>2000){var p=Math.max(0,Math.min(100,Math.round((mv-6000)/24)));
   setCard("cpin","Pin",'<div class="big">'+p+'%</div><div class="bar"><i style="width:'+p+'%"></i></div>'+stat("Điện áp",(mv/1000).toFixed(2).replace(".",",")+" V")+stat("Sạc",s.sac?"Đang sạc (đèn ngực hiện vạch pin)":"Không sạc")+(s.sref>4000?stat("Mức nghỉ để so",(s.sref/1000).toFixed(2).replace(".",",")+" V · chênh "+((mv-s.sref)/1000).toFixed(2).replace(".",",")+" V (cần ≥ 0,18 V để nhận ra đang sạc)"):"")+'<p><button class="btn ghost" id="sactest" type="button">Thử đèn báo sạc (12 giây)</button></p>'+note("Phần trăm là ước lượng theo điện áp của bộ pin 2S."))}
  else setCard("cpin","Pin",note("Chưa đo được điện áp pin."));
  setCard("cnet","Mạng",stat("Wi-Fi",s.ssid||"—")+stat("Tín hiệu",(s.rssi!=null?s.rssi+" dBm":"—"))+stat("Địa chỉ",s.ip||"—"));
  setCard("csen","Bánh xe",stat("Bánh trái",(s.l!=null?s.l+"%":"—"))+stat("Bánh phải",(s.r!=null?s.r+"%":"—"))+stat("Lỗi motor",s.fault?"Có lỗi":"Không")+stat("Cảm biến trước",(s.tof==null?"—":(s.tof<0?"Không thấy cảm biến":(s.tof>=8000?"Không thấy vật (xa)":(s.tof/10).toFixed(1)+" cm"))))+(s.tgt?note("Vật quá gần phía trước (dưới 5 cm): Rubi KHÔNG cho tiến."):note("Dưới 5 cm: không cho tiến. Từ 5 đến 12 cm: chạy chậm."))+stat("Mắt IR trái / phải",(s.irl?"Thấy":"Không")+" / "+(s.irr?"Thấy":"Không"))+(s.ft!=null?stat("Đi theo",["Chưa thấy đồng hồ (mắt IR không nhận mã)","Đang nhường vì có lệnh lái khác","Dừng vì ToF trước không chạy","Dừng vì bé cách dưới 30 cm","Đang đi theo","Mất đồng hồ, đang xoay tìm"][s.ft]||"—"):"")+(s.irc?stat("IR: tín hiệu thô trái / phải",s.irc.join(" / "))+stat("IR: khung đúng mã đồng hồ",s.irk.join(" / "))+note("Bật Đi theo trên đồng hồ rồi để cách mắt Rubi 30–50 cm. Số thô không tăng = mắt IR không nhận được gì (dây hoặc cảm biến). Số thô tăng mà khung đúng không tăng = nhận được nhưng đọc sai mã."):"")+stat("Nhảy theo nhạc",s.nn==null?"—":(s.nn?"Bật":"Tắt")+" · "+(s.nb?"đang nghe nhịp nhạc":"chưa nghe thấy nhịp"))+stat("Siêu âm trái / giữa / phải",!s.us?"Chưa nhận số từ bo đèn":[s.usl,s.usm,s.usr].map(function(v){return v>=9999?"—":(v/10).toFixed(0)+" cm"}).join(" / "))+stat("Độ trễ lớn nhất của bo bánh xe",s.lmax==null?"—":s.lmax+" ms")+note("Độ trễ dưới 150 ms là tốt. Trên 500 ms: bo bị chặn một lúc nên lệnh lái đến chậm.")+note("Siêu âm: đưa tay trước từng mắt (cách 10–30 cm), số phải đổi theo. \"—\" là không thấy vật."));
  bindPin()}
 function pill(c,t){return '<span class="pill '+c+'"><b></b>'+t+'</span>'}
 var B=[{n:"Bo màn hình",run:s&&s.dsv?String(s.dsv):"",lat:LAT.ds},{n:"DevKit (bánh xe)",run:ver,lat:LAT.dk},{n:"Camera",run:s&&s.cv?String(s.cv):CVR,lat:LAT.cam},{n:"Bo đèn (C3 Zero)",run:s&&s.c3v?String(s.c3v):"",lat:LAT.c3}];
 B.forEach(function(x){x.neu=!!(x.run&&x.lat&&x.run!==x.lat)});
 var moi=B.filter(function(x){return x.neu}).map(function(x){return x.n});
 var tb=$("vtb");
 if(tb)tb.innerHTML=B.map(function(x){return '<tr><td>'+x.n+'</td><td>'+esc(x.run||"—")+'</td><td>'+esc(x.lat||"—")+'</td><td>'+(!x.run?"Chưa báo về (bo tắt hoặc chưa nối Wi-Fi?)":!x.lat?"—":x.neu?pill("warn","Có bản mới"):pill("ok","Mới nhất"))+'</td></tr>'}).join("");
 var ups=$("ups");
 if(ups)ups.innerHTML=B.map(function(x){return '<div class="item"><div class="t">'+x.n+'<small>'+(!x.run?"Chưa báo phiên bản về (bo đang tắt hoặc chưa nối Wi-Fi)":x.neu?esc(x.run)+" → "+esc(x.lat)+" (bo tự cập nhật khi bật nguồn)":esc(x.run)+", đã mới nhất")+'</small></div>'+(x.neu?'<button class="btn" disabled>Tự cập nhật khi bật nguồn</button>':'<button class="btn ghost" disabled>'+(x.run?"Mới nhất":"—")+'</button>')+'</div>'}).join("");
 var al=document.querySelector(".alert"),dt=document.querySelector(".drawer .dot"),dkNew=moi.length>0;
 if(al){al.style.display=dkNew?"":"none";if(dkNew){var b=al.querySelector("b");if(b)b.textContent=moi.join(", ")+" có bản mới.";var sp=al.querySelector("span");if(sp&&sp.lastChild&&sp.lastChild.nodeType===3)sp.lastChild.textContent=" Robot sẽ tự cập nhật khi bật nguồn lại."}}
 if(dt)dt.style.display=dkNew?"":"none";
 renderSd(s,ok);
 var hp=$("hpv"),hb=$("hpb"),hw=$("hwv"),stt=$("state");
 if(hp){var mv2=ok?(+s.bat_mv||0):0,pp=mv2>2000?Math.max(0,Math.min(100,Math.round((mv2-6000)/24))):null;hp.textContent=pp==null?"—":pp+"%"+(ok&&s.sac?" ⚡":"");if(hb)hb.style.width=(pp||0)+"%";if(hw)hw.textContent=ok&&s.rssi!=null?s.rssi+" dBm":"—";if(stt)stt.textContent=!s?"Chưa kết nối với Rubi":"Sẵn sàng chơi cùng bé";var ht=$("hoctoan"),tq=ok&&s.toan;if(ht){if(tq&&(tq.s>0||tq.l>0)){ht.hidden=false;ht.textContent="📘 Học toán: "+(tq.l>0?"hôm nay "+tq.l+" lượt, đúng "+tq.d+"/"+tq.c+" câu · ":"hôm nay chưa học · ")+tq.s+" sao"+(tq.k>=2?" · "+tq.k+" ngày liền":"")}else ht.hidden=true}var ts=$("toan-st");if(ts&&tq&&(tq.s>0||tq.l>0))ts.textContent="⭐ "+tq.s+" sao · "+(tq.l>0?"hôm nay "+tq.l+" lượt, đúng "+tq.d+"/"+tq.c+" câu":"hôm nay chưa học")+(tq.k>=2?" · "+tq.k+" ngày liền":"")}}
function conn(){var c=$("conn"),n=$("demonote");
 if(c)c.innerHTML='<b></b>'+(ST?"Đã nối Rubi":"Chưa kết nối với Rubi");
 if(n)n.textContent="Đã nối Rubi thật: Điều khiển lái xe, Tình trạng và Cập nhật. Thẻ nhớ hiện số thật. Camera xem thật qua khóa xem từ xa (nhập một lần ở mục Xem Rubi). Các mục còn lại (đèn, trò chơi) vẫn là mẫu."}
/* Phiên bản camera: DevKit chỉ biết nếu camera tìm được rubi.local trong mạng nhà; nếu không, đọc từ máy chủ trung gian (camera tự báo ở đó) */
var CVR="",RHOST="",CVAT=0;
function relayCv(){if(!LIVE||(ST&&ST.cv)){CVR="";return Promise.resolve()}
 var k="";try{k=localStorage.getItem("rubi_rkey")||""}catch(e){}
 if(!/^[A-Za-z0-9]{10,40}$/.test(k)||Date.now()-CVAT<20000)return Promise.resolve();
 CVAT=Date.now();
 var h=RHOST?Promise.resolve(RHOST):fetch("https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/relay-cfg/relay.json?_="+Math.floor(Date.now()/60000),{cache:"no-store"}).then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(j){if(!j||!/^[A-Za-z0-9.-]+$/.test(j.host||""))throw 0;RHOST=j.host;return RHOST});
 return h.then(function(x){return fetch("https://"+x+"/info?k="+k,{cache:"no-store"})}).then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(j){CVR=j&&j.cv&&/^[A-Za-z0-9.-]{1,15}$/.test(j.cv)?j.cv:""}).catch(function(){})}
function refresh(){return api("/api/status").then(function(j){ST=j;ledSync();mdSync()}).catch(function(){ST=null}).then(loadLat).then(relayCv).then(function(){render();conn()})}
function watching(){var h=(location.hash||"#trang-chu").slice(1);return h==="tinh-trang"||h==="cap-nhat"||h==="trang-chu"||h==="the-nho"}
addEventListener("hashchange",function(){if(watching())refresh()});
setInterval(function(){if(!document.hidden&&watching())refresh()},5000);
/* ---- Truyện tranh thật: danh sách từ thẻ nhớ của Rubi (qua DevKit), bấm để mở trên màn hình Rubi ---- */
var tyKey="";
function loadTruyen(){var c=document.querySelector("#v-truyen-tranh .card");if(!c)return;
 api("/api/truyen").then(function(j){
  if(j&&j.err==="pin")return;
  var l=(j&&j.list)||[],k=JSON.stringify(l)+(j&&j.co);if(k===tyKey)return;tyKey=k;
  if(!l.length){c.innerHTML='<h2>Truyện tranh</h2>'+note(j&&j.co?"Thẻ nhớ của Rubi chưa có truyện nào.":"Chưa nhận được danh sách từ bo màn hình. Bo gửi mỗi 20 giây khi đang rảnh, đợi một chút rồi thử lại.")}
  else c.innerHTML='<h2>Truyện tranh ('+l.length+')</h2><div class="list">'+l.map(function(b){return '<div class="item"><div class="t">'+esc(b.t)+'</div><button class="btn" data-id="'+esc(b.id)+'">▶ Mở trên Rubi</button></div>'}).join("")+'</div>'+note("Truyện sẽ hiện và được đọc trên màn hình Rubi. Muốn dừng, chạm vào màn hình Rubi.");
 }).catch(function(){})}
document.addEventListener("click",function(e){var b=e.target.closest("#v-truyen-tranh button[data-id]");if(!b)return;
 b.disabled=true;api("/api/truyen?mo="+encodeURIComponent(b.dataset.id)).then(function(j){toast(j&&j.ok?"Đã gửi lệnh, xem màn hình Rubi":"Không mở được truyện")}).catch(function(){toast("Không gọi được Rubi")}).then(function(){setTimeout(function(){b.disabled=false},2500)})});
addEventListener("hashchange",function(){if((location.hash||"").slice(1)==="truyen-tranh")loadTruyen()});
setInterval(function(){if(!document.hidden&&(location.hash||"").slice(1)==="truyen-tranh")loadTruyen()},5000);
if((location.hash||"").slice(1)==="truyen-tranh")loadTruyen();
/* ---- Mọi mục trong menu của Rubi cũng có trên web: lệnh gửi qua DevKit xuống bo màn hình ---- */
function lenh(c,msg){return api("/api/lenh?c="+c).then(function(j){toast(j&&j.ok?(msg||"Đã gửi, xem màn hình Rubi"):"Không gửi được lệnh")}).catch(function(){toast("Không gọi được Rubi")})}
function btns(arr){return '<div class="acts">'+arr.map(function(b){return '<button class="btn" data-c="'+b[0]+'">'+b[1]+'</button>'}).join("")+'</div>'}
var HOLD='<p class="hint">Rubi sẽ mở mục này trên màn hình. Muốn dừng, bấm "Dừng" hoặc chạm màn hình Rubi.</p>';
(function(){
 var c=$("c-anh");if(c)c.innerHTML='<h2>Tiếng Anh giao tiếp</h2>'+btns([["en","Mở các bài Tiếng Anh trên Rubi"]])+'<p class="hint">Rubi mở danh sách bài trên màn hình, bé chạm để chọn bài. Bài mới chép vào thẻ nhớ (thư mục rubi/anh) sẽ tự hiện trong danh sách.</p>';
 c=$("c-hoc");if(c)c.innerHTML='<h2>Học song ngữ</h2>'+btns([["h0","Trái cây"],["h1","Động vật"],["h2","Đồ vật"],["h3","Hình khối"]])+HOLD;
 var cc=document.querySelector("#v-choi-cung");
 if(cc){var d=document.createElement("div");d.className="card";d.innerHTML='<h2>Đi ngủ, đồng hồ, hẹn giờ</h2>'+btns([["sleep","Đi ngủ (hát ru 30 phút)"],["clock","Đồng hồ"],["t2","Hẹn 2 phút"],["t5","Hẹn 5 phút"],["t10","Hẹn 10 phút"],["t20","Hẹn 20 phút"],["huy","■ Dừng và đóng menu"]])+HOLD;cc.appendChild(d)}
 var st=$("v-cai-dat");
 if(st){var e=document.createElement("div");e.className="card";e.innerHTML='<h2>Âm lượng Rubi</h2>'+btns([["vdown","− Nhỏ bớt"],["vup","+ To hơn"]]);st.insertBefore(e,st.firstChild)}
 document.addEventListener("click",function(ev){var b=ev.target.closest("[data-c]");if(!b)return;if(b.tagName==="BUTTON")b.disabled=true;lenh(b.dataset.c);setTimeout(function(){b.disabled=false},1500)});
})();
var nhKey="";
function loadNhac(){var c=document.querySelector("#v-bai-hat .card");if(!c)return;
 api("/api/nhac").then(function(j){
  if(j&&j.err==="pin")return;
  var l=(j&&j.list)||[],k=JSON.stringify(l)+(j&&j.co);if(k===nhKey)return;nhKey=k;
  if(!l.length){c.innerHTML='<h2>Bài hát</h2>'+note(j&&j.co?"Thẻ nhớ của Rubi chưa có bài hát nào.":"Chưa nhận được danh sách từ bo màn hình. Bo gửi mỗi 20 giây khi đang rảnh, đợi một chút rồi thử lại.")+'<p class="hint" id="nhdg"></p>';
   if(!(j&&j.co))api("/api/status").then(function(t){var e=$("nhdg");if(!e||!t||t.l2n==null)return;e.textContent="Chẩn đoán: bo màn hình đã gửi "+t.l2n+" dòng"+(t.l2a>=0?" (dòng cuối cách đây "+t.l2a+" giây)":"")+"; danh sách bài hát nhận "+t.nyc+" lần"+(t.nya>=0?" (lần cuối cách đây "+t.nya+" giây)":"")+"."}).catch(function(){})}
  else c.innerHTML='<h2>Bài hát ('+l.length+')</h2><div class="list">'+l.map(function(b){return '<div class="item"><div class="t">'+esc(b.t)+'</div><button class="btn" data-c="p'+b.i+'">▶ Phát</button></div>'}).join("")+'</div><button class="btn" data-c="huy" style="margin-top:10px;background:#d64545">■ Dừng nhạc</button>'+note("Nhạc phát trên loa Rubi. Muốn dừng, bấm Dừng nhạc hoặc chạm màn hình Rubi.");
 }).catch(function(){})}
addEventListener("hashchange",function(){if((location.hash||"").slice(1)==="bai-hat")loadNhac()});
setInterval(function(){if(!document.hidden&&(location.hash||"").slice(1)==="bai-hat")loadNhac()},5000);
if((location.hash||"").slice(1)==="bai-hat")loadNhac();
/* ---- Khóa khi đang cập nhật: bo màn hình báo "upd" qua DevKit; DevKit tự nạp/khởi động lại thì mất kết nối nên cũng khóa ---- */
var LK=null,okOnce=false,fails=0,verPrev="";
function lockUI(on,t,sub){
 if(!LK){LK=document.createElement("div");LK.setAttribute("style","position:fixed;inset:0;z-index:99999;background:rgba(15,20,30,.92);color:#fff;display:none;align-items:center;justify-content:center;text-align:center;padding:24px;font-family:inherit");
  LK.innerHTML='<div><div style="font-size:42px">⏳</div><div id="lkt" style="font-size:22px;font-weight:700;margin:10px 0"></div><div id="lks" style="font-size:15px;opacity:.85;line-height:1.5"></div></div>';document.body.appendChild(LK)}
 if(on){document.getElementById("lkt").textContent=t;document.getElementById("lks").textContent=sub;if(LK.style.display!=="flex"){stopAll();LK.style.display="flex"}}
 else LK.style.display="none"}
var failAt=0;
function pollUpd(){api("/api/status").then(function(j){
  fails=0;failAt=0;okOnce=true;
  if(!ST||ST.auth!==j.auth){ST=j;render()}else ST=j;
  conn();
  if(j.upd){lockUI(true,"Đang cập nhật "+(j.upd==="cam"?"camera":"bo màn hình"),"Đừng tắt nguồn Rubi. Mọi tính năng bị khóa cho đến khi cập nhật xong.")}
  else{var was=LK&&LK.style.display==="flex";lockUI(false);
   if(was){toast(j.ver&&verPrev&&j.ver!==verPrev?"Cập nhật xong: DevKit bản "+j.ver:"Đã nối lại, mở khóa");refresh()}}
  if(j.ver)verPrev=String(j.ver)
 }).catch(function(){
  if(!okOnce)return;
  if(++fails<2)return;
  if(!failAt)failAt=Date.now();
  if(Date.now()-failAt<45000)lockUI(true,"Đang cập nhật hoặc khởi động lại","Rubi đang nạp bản mới hoặc vừa mất kết nối. Trang sẽ tự mở khóa khi Rubi nối lại.");
  else{lockUI(false);if(ST){ST=null;render()}}
  conn()})}
setInterval(pollUpd,2500);
refresh();
}else{var c0=$("conn"),n0=$("demonote");
 if(c0){c0.className="pill warn";c0.innerHTML="<b></b>Chưa kết nối với Rubi"}
 var RAW2="https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/";
 function man2(br){return fetch(RAW2+br+"/manifest.json?t="+Date.now(),{cache:"no-store"}).then(function(r){return r.json()}).then(function(j){return j&&j.version?String(j.version):""}).catch(function(){return ""})}
 var al0=document.querySelector(".alert"),dt0=document.querySelector(".drawer .dot");if(al0)al0.style.display="none";if(dt0)dt0.style.display="none";
 Promise.all([man2("ota"),man2("ota-devkit"),man2("ota-cam"),man2("ota-c3zero")]).then(function(a){
  var nm=["Bo màn hình","DevKit (bánh xe)","Camera","Bo đèn (C3 Zero)"],tb0=$("vtb"),up0=$("ups");
  if(tb0)tb0.innerHTML=nm.map(function(n,i){return '<tr><td>'+n+'</td><td>—</td><td>'+(a[i]||"—")+'</td><td>Mở từ rubi.local để biết bản đang chạy</td></tr>'}).join("");
  if(up0)up0.innerHTML=nm.map(function(n,i){return '<div class="item"><div class="t">'+n+'<small>Bản mới nhất: '+(a[i]||"—")+'. Bản đang chạy chỉ hiện khi mở từ http://rubi.local</small></div><button class="btn ghost" disabled>Tự cập nhật</button></div>'}).join("")});
 if(n0)n0.innerHTML="<b>Chưa kết nối với Rubi.</b> Bạn đang xem bản mẫu: số liệu và nút bấm chưa điều khiển robot. Để điều khiển, nối điện thoại vào cùng Wi-Fi với Rubi rồi mở <b>http://rubi.local</b> hoặc quét mã QR trên màn hình của Rubi."}

function tgSync(){if(!LIVE)return;api("/api/status").then(function(j){var e=$("tgs");if(!e||!j)return;e.textContent=j.tg?("Đã bật"+(j.tgbot?" (bot @"+j.tgbot+")":"")+". Bố mẹ sẽ nhận tin trên Telegram."):(j.tgtok?"Đã có token nhưng chưa tìm thấy cuộc trò chuyện: hãy gửi /start cho bot trên Telegram rồi bấm Lưu lại.":"Chưa cài đặt.")}).catch(function(){})}
var tgErr={token:"Token không đúng.",wifi:"Rubi chưa nối Wi-Fi.",mang:"Không nối được Telegram, thử lại sau.",chua:"Chưa cài Telegram."};
if($("tgsave")){
$("tgsave").onclick=function(){if(!LIVE)return toast("Mở từ http://rubi.local để cài đặt");var t=$("tgt").value.trim();if(!t)return toast("Dán token của bot vào trước");var b=this;b.disabled=true;toast("Đang kiểm tra...");api("/api/tg?token="+encodeURIComponent(t)).then(function(j){if(j&&j.ok){$("tgt").value="";toast(j.tg?"Đã bật thông báo":"Lưu token rồi, hãy gửi /start cho bot")}else toast((j&&tgErr[j.err])||"Không lưu được");tgSync()}).catch(function(){toast("Không gọi được Rubi")}).then(function(){b.disabled=false})};
$("tgtest").onclick=function(){if(!LIVE)return toast("Mở từ http://rubi.local để thử");api("/api/tgtest").then(function(j){toast(j&&j.ok?"Đã gửi tin thử, xem Telegram":(j&&tgErr[j.err])||"Không gửi được")}).catch(function(){toast("Không gọi được Rubi")})};
$("tgoff").onclick=function(){if(!LIVE)return toast("Mở từ http://rubi.local để tắt");api("/api/tg?off=1").then(function(j){toast(j&&j.ok?"Đã tắt thông báo":"Không tắt được");tgSync()}).catch(function(){toast("Không gọi được Rubi")})};
setTimeout(tgSync,1200)}

var TBN=["Đánh răng","Ăn cơm","Học bài","Đi tắm","Đi ngủ","Dọn đồ chơi","Uống nước","Đọc sách"],TB=[];
function tbOpts(sel){return TBN.map(function(n,i){return '<option value="'+i+'"'+(i===sel?" selected":"")+'>'+n+'</option>'}).join("")}
function tbDraw(){var l=$("tbl");if(!l)return;l.innerHTML=TB.length?TB.map(function(r,i){return '<div class="field" style="flex-direction:row;gap:8px;align-items:center"><img alt="" width="40" height="40" style="border-radius:10px" src="'+BASE+'img/viec-'+r.k+'.webp"><input type="time" data-i="'+i+'" data-f="h" value="'+r.h+'"><select data-i="'+i+'" data-f="k">'+tbOpts(r.k)+'</select><button class="btn ghost" data-d="'+i+'" aria-label="Xóa">✕</button></div>'}).join(""):'<p class="hint">Chưa có việc nào.</p>'}
function tbLoad(){if(!LIVE)return;api("/api/tb").then(function(j){if(!j||!j.ok)return;TB=(j.ds?j.ds.split(","):[]).map(function(x){var p=x.split(":");return{h:p[0].slice(0,2)+":"+p[0].slice(2),k:+p[1]}});tbDraw()}).catch(function(){})}
if($("tbl")){
$("tbk").innerHTML=tbOpts(0);
$("tbl").addEventListener("change",function(e){var t=e.target,i=+t.dataset.i;if(isNaN(i)||!TB[i])return;if(t.dataset.f==="h")TB[i].h=t.value||"00:00";else{TB[i].k=+t.value;tbDraw()}});
$("tbl").addEventListener("click",function(e){var b=e.target.closest("[data-d]");if(!b)return;TB.splice(+b.dataset.d,1);tbDraw()});
$("tbadd").onclick=function(){if(TB.length>=10)return toast("Tối đa 10 việc");TB.push({h:"20:30",k:0});tbDraw()};
$("tbsave").onclick=function(){if(!LIVE)return toast("Mở từ http://rubi.local để lưu");var ds=TB.map(function(r){return r.h.replace(":","")+":"+r.k}).join(",");api("/api/tb?set="+encodeURIComponent(ds)).then(function(j){toast(j&&j.ok?(j.gio?"Đã lưu thời gian biểu":"Đã lưu (Rubi chưa có giờ, cần nối Wi-Fi)"):"Không lưu được");tbLoad()}).catch(function(){toast("Không gọi được Rubi")})};
$("tbtest").onclick=function(){if(!LIVE)return toast("Mở từ http://rubi.local để thử");api("/api/tbtest?k="+$("tbk").value).then(function(j){toast(j&&j.ok?"Đã nhắc thử: xem đồng hồ và nghe Rubi":"Không nhắc được")}).catch(function(){toast("Không gọi được Rubi")})};
setTimeout(tbLoad,1500)}

/* ---- Xem Rubi từ xa: camera -> máy chủ trung gian Cloudflare -> trang này (không cần cùng Wi-Fi) ---- */
(function(){
var CFG="https://raw.githubusercontent.com/quangtrung06021995-design/rubi-firmware/relay-cfg/relay.json";
var host=null,ws=null,key="",paused=false,retry=0,timer=null,beat=null,lastUrl=null,frames=0,fpsT=Date.now(),lastMsg=0,active=false;
var lastW=0,rot=270,drvOn=false,drvT=null,drvL=0,drvR=0,devOn=false,talking=false,listening=false,actx=null,mstream=null,mproc=null,msrc=null,lbeat=null,nextT=0,rsAcc=0,rsN=0,rsPos=0,pend=[];
(function(){var v=lod0("rubi_rrot");if(v!==""&&[0,90,180,270].indexOf(+v)>=0)rot=+v})();
function lod0(k){try{return localStorage.getItem(k)||""}catch(e){return ""}}
function layoutRot(){var s=$("rscreen"),im=$("rimg"),w=s.clientWidth,h=s.clientHeight;if(!w||!h)return;
 var sw=rot===90||rot===270;im.style.width=(sw?h:w)+"px";im.style.height=(sw?w:h)+"px";im.style.transform="translate(-50%,-50%) rotate("+rot+"deg)"}
function applyRot(){$("rscreen").classList.toggle("v",rot===90||rot===270);layoutRot();setTimeout(layoutRot,60)}
function sto(k,v){try{if(v===null)localStorage.removeItem(k);else localStorage.setItem(k,v)}catch(e){}}
function lod(k){try{return localStorage.getItem(k)||""}catch(e){return ""}}
function say(t){$("rmsg").textContent=t;$("rmsg").style.display="flex";$("rimg").style.display="none";$("rlive").hidden=true;$("rfps").hidden=true}
function st(t,on){$("rst").textContent=t;$("rdot").className="rdot"+(on?" on":"")}
function getHost(){if(host)return Promise.resolve(host);
 return fetch(CFG+"?_="+Math.floor(Date.now()/60000),{cache:"no-store"}).then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(j){if(!j||!/^[A-Za-z0-9.-]+$/.test(j.host||""))throw 0;host=j.host;return host})}
function drop(){var s=ws;ws=null;if(s){try{s.close(1000,"bye")}catch(e){}}}
function tell(t){if(ws&&ws.readyState===1){try{ws.send(t)}catch(x){}}}
function uiTalk(){var t=$("rtalk"),l=$("rlisten"),m=$("rtkmsg");if(!t)return;
 t.disabled=!devOn;l.disabled=!devOn;
 t.textContent=talking?"■ Dừng nói":"🎤 Nói với bé";l.textContent=listening?"■ Dừng nghe":"🔊 Nghe Rubi";
 t.classList.toggle("on",talking);l.classList.toggle("on",listening);
 m.textContent=!ws||ws.readyState!==1?"":(devOn?(talking?"Đang nói: bé nghe thấy giọng bạn trên loa Rubi.":(listening?"Đang nghe tiếng trong phòng. Màn hình Rubi báo \"Bố mẹ đang nghe\".":"")):"Bo màn hình Rubi chưa kết nối ra mạng nên chưa nói/nghe được.")}
function endTalk(){if(!talking)return;talking=false;pend=[];
 try{if(mproc){mproc.onaudioprocess=null;mproc.disconnect()}if(msrc)msrc.disconnect()}catch(x){}
 mproc=null;msrc=null;if(mstream){mstream.getTracks().forEach(function(t){t.stop()});mstream=null}
 tell("t:0");uiTalk()}
function drvSend(){tell("d:"+drvL+"_"+drvR)}
function drvSet(l,r){drvL=l;drvR=r;clearInterval(drvT);drvT=null;
 if(l||r){drvSend();drvT=setInterval(drvSend,250)}else{drvSend();setTimeout(drvSend,120);setTimeout(drvSend,300)}}
function endDrive(){drvSet(0,0);if(drvOn){drvOn=false;uiDrive()}}
function uiDrive(){var b=$("rdon");if(!b)return;b.disabled=!devOn;b.textContent=drvOn?"Tắt lái từ xa":"Bật lái từ xa";b.classList.toggle("on",drvOn);$("rpad").hidden=!drvOn}
function endListen(){if(!listening)return;listening=false;clearInterval(lbeat);lbeat=null;tell("l:0");uiTalk()}
function stop(){endDrive();endTalk();endListen();clearTimeout(timer);clearInterval(beat);beat=null;drop();frames=0;devOn=false;uiTalk()}
function ctxOk(){if(!actx){var C=window.AudioContext||window.webkitAudioContext;if(!C)return false;actx=new C()}if(actx.state==="suspended")actx.resume();return true}
function playRubi(buf){if(!listening||talking||!actx)return;var n=(buf.byteLength-1)>>1;if(n<=0)return;
 var dv=new DataView(buf,1,n*2),ab=actx.createBuffer(1,n,16000),d=ab.getChannelData(0);
 for(var i=0;i<n;i++)d[i]=dv.getInt16(i*2,true)/32768;
 var src=actx.createBufferSource();src.buffer=ab;src.connect(actx.destination);
 var t=actx.currentTime;if(nextT<t+0.05||nextT>t+1.5)nextT=t+0.2;src.start(nextT);nextT+=ab.duration}
function sendPcm(){while(pend.length>=960){var fr=pend.splice(0,960),b=new ArrayBuffer(1+1920),dv=new DataView(b);dv.setUint8(0,0xA0);
 for(var i=0;i<960;i++)dv.setInt16(1+i*2,fr[i],true);
 if(ws&&ws.readyState===1&&ws.bufferedAmount<60000){try{ws.send(b)}catch(x){}}}}
function startTalk(){
 if(!window.isSecureContext||!navigator.mediaDevices||!navigator.mediaDevices.getUserMedia){toast("Mở trang bằng https://rubi-web-eight.vercel.app để dùng micro (không dùng được từ http://rubi.local)");return}
 if(!ctxOk()){toast("Trình duyệt không hỗ trợ âm thanh");return}
 navigator.mediaDevices.getUserMedia({audio:{echoCancellation:true,noiseSuppression:true,autoGainControl:true}}).then(function(st){
  if(!active||!devOn||talking){st.getTracks().forEach(function(t){t.stop()});return}
  mstream=st;msrc=actx.createMediaStreamSource(st);mproc=actx.createScriptProcessor(4096,1,1);
  var ratio=actx.sampleRate/16000;rsAcc=0;rsN=0;rsPos=0;pend=[];
  mproc.onaudioprocess=function(e){var inp=e.inputBuffer.getChannelData(0);
   for(var i=0;i<inp.length;i++){rsAcc+=inp[i];rsN++;rsPos++;
    if(rsPos>=ratio){rsPos-=ratio;var v=rsAcc/rsN;rsAcc=0;rsN=0;v=Math.max(-1,Math.min(1,v));pend.push(v<0?v*32768:v*32767)}}
   sendPcm()};
  var z=actx.createGain();z.gain.value=0;msrc.connect(mproc);mproc.connect(z);z.connect(actx.destination);
  talking=true;tell("t:1");uiTalk()
 }).catch(function(){toast("Chưa được cấp quyền micro. Cho phép micro cho trang này rồi thử lại")})}
function startListen(){if(!ctxOk()){toast("Trình duyệt không hỗ trợ âm thanh");return}
 listening=true;nextT=0;tell("l:1");clearInterval(lbeat);lbeat=setInterval(function(){tell("l:1")},20000);uiTalk()}
function connect(){clearTimeout(timer);if(!active||document.hidden||!key)return;
 getHost().then(function(h){
  if(!active)return;
  var s=new WebSocket("wss://"+h+"/ws?role=view&k="+encodeURIComponent(key));s.binaryType="arraybuffer";ws=s;
  s.onopen=function(){retry=0;lastMsg=Date.now();st("Đã nối máy chủ, đang chờ camera...",false);uiTalk()};
  s.onmessage=function(e){lastMsg=Date.now();
   if(typeof e.data==="string"){var j;try{j=JSON.parse(e.data)}catch(x){return}
    if(j.t==="s"){if(typeof j.rot==="number"&&j.rot!==rot&&[0,90,180,270].indexOf(j.rot)>=0){rot=j.rot;sto("rubi_rrot",String(rot));applyRot()}
     var dv0=!!j.dev;if(dv0!==devOn){devOn=dv0;if(!devOn){endDrive();endTalk();endListen()}uiTalk();uiDrive()}
     if(!j.cam){say("Camera Rubi chưa kết nối ra mạng.\nKiểm tra Rubi đã bật nguồn, có Wi-Fi và đã cài khóa từ xa.");st("Camera ngoại tuyến",false)}
     else{st("Camera đã kết nối",true);if(!frames)say("Camera đã kết nối, đang chờ hình...")}}
    return}
   var b0=new Uint8Array(e.data,0,1)[0];
   if(b0===0xA1){playRubi(e.data);return}
   if(paused||b0!==0xFF)return;
   var u=URL.createObjectURL(new Blob([e.data],{type:"image/jpeg"})),im=$("rimg");
   im.onload=function(){if(lastUrl)URL.revokeObjectURL(lastUrl);lastUrl=u;if(!lastW||lastW!==im.naturalWidth){lastW=im.naturalWidth;layoutRot()}};im.src=u;im.style.display="block";$("rmsg").style.display="none";$("rlive").hidden=false;
   frames++;var n=Date.now();if(n-fpsT>=2000){$("rfps").textContent=(frames*1000/(n-fpsT)).toFixed(0)+" hình/giây";$("rfps").hidden=false;frames=0;fpsT=n}};
  s.onclose=function(){if(ws!==s)return;drvL=drvR=0;clearInterval(drvT);drvT=null;drvOn=false;uiDrive();endTalk();endListen();devOn=false;uiTalk();ws=null;frames=0;st("Mất kết nối, thử lại...",false);retry=Math.min(retry+1,6);timer=setTimeout(connect,Math.min(1000*retry*retry,20000))};
  s.onerror=function(){try{s.close()}catch(x){}};
 }).catch(function(){if(!active)return;say("Chưa tìm thấy máy chủ trung gian.\nNếu mới cài, đợi vài phút rồi thử lại.");st("Chưa có địa chỉ máy chủ",false);retry=Math.min(retry+1,6);timer=setTimeout(connect,Math.min(3000*retry,20000))})}
function begin(){applyRot();$("rkeybox").hidden=true;$("rscreen").parentNode.hidden=false;$("rdrive").hidden=false;say("Đang kết nối...");st("Đang kết nối...",false);stop();retry=0;
 // nhịp tim mỗi 15 giây; im 40 giây = kết nối chết âm thầm -> nối lại
 beat=setInterval(function(){if(!ws||document.hidden)return;if(Date.now()-lastMsg>40000){drop();frames=0;retry=0;st("Mất kết nối, thử lại...",false);connect();return}if(ws&&ws.readyState===1){try{ws.send("h")}catch(x){}}},15000);
 connect()}
function ask(){stop();$("rdrive").hidden=true;$("rscreen").parentNode.hidden=true;$("rkeybox").hidden=false;$("rkey").value="";}
// Mở từ http://rubi.local: gửi khóa cho DevKit để bo màn hình Rubi tự nối ra máy chủ (cần cho nói chuyện từ xa)
function pushKey(){if(!LIVE||!key)return;api("/api/rkey?set="+encodeURIComponent(key)).then(function(j){if(j&&j.ok)toast("Đã gửi khóa cho Rubi")}).catch(function(){})}
var homeP=null,homeN=null;
function mount(ctl){var s=$("rscreen"),slot=$("cslot");if(!slot)return;
 if(ctl){if(!homeP){homeP=s.parentNode;homeN=s.nextSibling}if(s.parentNode!==slot)slot.appendChild(s);$("screen").hidden=true;slot.hidden=false}
 else{if(homeP&&s.parentNode!==homeP)homeP.insertBefore(s,homeN);$("screen").hidden=false;slot.hidden=true}}
window.__rubiRemote=function(on,ctl){active=on;if(!on){mount(false);stop();return}
 mount(!!ctl);linkSync();setTimeout(applyRot,50);key=lod("rubi_rkey");
 if(key){if(!ctl)pushKey();begin()}
 else if(ctl){stop();$("rscreen").parentNode.hidden=false;applyRot();say("Chưa có khóa xem từ xa.\nVào mục Xem Rubi, nhập khóa một lần, rồi quay lại đây.");st("Chưa có khóa",false)}
 else ask()};
$("rdon").onclick=function(){if(drvOn)endDrive();else{drvOn=true;uiDrive();toast("Giữ nút mũi tên để Rubi đi, thả ra là dừng")}};
(function(){var joy=$("rjoy"),k=$("rknob"),id=null,ux=0,uy=0;
 function set(x,y){ux=x;uy=y;var R=joy.clientWidth/2-k.clientWidth/2,m=Math.hypot(x,y);if(m>1){x/=m;y/=m;m=1}
  k.style.transform="translate(calc(-50% + "+(x*R)+"px),calc(-50% + "+(-y*R)+"px))";k.classList.toggle("act",m>.15);
  if(m<.15){drvSet(0,0);return}
  var mx=+$("rspd").value,mix=stickMix(x,y,mx,1);drvSet(mix[0]===0?0:mix[0],mix[1])}   // the relay side already lifts any non-zero value to the minimum motor power
 function pos(e){var r=joy.getBoundingClientRect(),R=joy.clientWidth/2-k.clientWidth/2;set((e.clientX-r.left-r.width/2)/R,-(e.clientY-r.top-r.height/2)/R)}
 joy.addEventListener("pointerdown",function(e){if(!drvOn)return;e.preventDefault();id=e.pointerId;try{joy.setPointerCapture(id)}catch(x){}pos(e)});
 joy.addEventListener("pointermove",function(e){if(e.pointerId===id)pos(e)});
 function off(e){if(!e||e.pointerId===id){id=null;set(0,0)}}
 ["pointerup","pointercancel","lostpointercapture"].forEach(function(n){joy.addEventListener(n,off)});
 $("rspd").oninput=function(){$("rspdv").textContent=this.value;if(id!==null)set(ux,uy)};
 document.addEventListener("visibilitychange",function(){if(document.hidden)off()});
 addEventListener("blur",function(){off()})
})();
$("rtalk").onclick=function(){if(talking)endTalk();else{if(listening)endListen();startTalk()}};
$("rlisten").onclick=function(){if(listening)endListen();else{if(talking)endTalk();startListen()}};
$("rok").onclick=function(){var k=$("rkey").value.trim();if(!/^[A-Za-z0-9]{10,40}$/.test(k)){toast("Khóa phải dài 10-40 ký tự, chỉ gồm chữ và số");return}key=k;sto("rubi_rkey",k);pushKey();begin()};
$("rkey").onkeydown=function(e){if(e.key==="Enter")$("rok").onclick()};
$("rchg").onclick=function(){sto("rubi_rkey",null);key="";ask()};
$("rpause").onclick=function(){paused=!paused;this.textContent=paused?"Tiếp tục":"Tạm dừng"};
$("rfull").onclick=function(){var el=$("rscreen");(el.requestFullscreen||el.webkitRequestFullscreen||function(){}).call(el)};
// Công tắc kết nối từ xa của bo màn hình Rubi (chỉ dùng được từ http://rubi.local): tắt khi cần so sánh hoặc nghi ngờ gây lỗi tiếng
function linkUi(off){var b=$("rlink");b.hidden=false;b.textContent=off?"Kết nối từ xa của Rubi: ĐANG TẮT (bấm để bật)":"Kết nối từ xa của Rubi: đang bật (bấm để tắt)"}
function linkSync(){if(!LIVE)return;api("/api/status").then(function(j){if(j&&j.auth!==false&&typeof j.rko==="boolean")linkUi(j.rko)}).catch(function(){})}
$("rlink").onclick=function(){var off=/ĐANG TẮT/.test(this.textContent);api("/api/rkey?off="+(off?"0":"1")).then(function(j){if(j&&j.ok){linkUi(!!j.off);toast(j.off?"Đã tắt kết nối từ xa của Rubi (xem, nói, lái sẽ không dùng được)":"Đã bật lại, đợi khoảng 20 giây")}}).catch(function(){toast("Không gọi được Rubi")})};
$("rrot").onclick=function(){rot=(rot+90)%360;sto("rubi_rrot",String(rot));applyRot();tell("o:"+rot)};
addEventListener("resize",layoutRot);document.addEventListener("fullscreenchange",function(){setTimeout(layoutRot,80)});document.addEventListener("webkitfullscreenchange",function(){setTimeout(layoutRot,80)});
$("rsnap").onclick=function(){var im=$("rimg");if(!im.src||im.style.display==="none")return toast("Chưa có hình để chụp");
 var c=document.createElement("canvas"),sw=rot===90||rot===270,nw=im.naturalWidth,nh=im.naturalHeight;c.width=sw?nh:nw;c.height=sw?nw:nh;
 var cx=c.getContext("2d");cx.translate(c.width/2,c.height/2);cx.rotate(rot*Math.PI/180);cx.drawImage(im,-nw/2,-nh/2);
 c.toBlob(function(b){var a=document.createElement("a");a.href=URL.createObjectURL(b);a.download="rubi-"+new Date().toISOString().replace(/[:.]/g,"-")+".jpg";a.click();setTimeout(function(){URL.revokeObjectURL(a.href)},2000)},"image/jpeg",.92)};
// tiết kiệm dữ liệu và pin camera: ẩn trang thì ngắt, quay lại thì nối
document.addEventListener("visibilitychange",function(){if(!active||!key)return;if(document.hidden)stop();else{retry=0;begin()}});
addEventListener("pagehide",function(){stop()});
$("snap").onclick=function(){$("rsnap").onclick()};
$("full").onclick=function(){$("rfull").onclick()};
$("camoff").onclick=function(){$("rpause").onclick.call($("rpause"));this.textContent=paused?"Bật camera":"Tắt camera"};
if((location.hash||"")==="#xem-tu-xa")window.__rubiRemote(true);
if((location.hash||"")==="#dieu-khien")window.__rubiRemote(true,true);
})();
})();
