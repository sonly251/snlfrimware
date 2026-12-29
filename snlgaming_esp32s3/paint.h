#ifndef _paint_h
#define _paint_h

#include <WebServer.h>
#include <SD.h>

#define PT_DIR   "/pictures"
#define PT_W     320                    // холст рисовалки = весь экран 320x170
#define PT_H     170
#define PT_STRIDE (PT_W / 2)           // 160 байт на строку
#define PT_BYTES (PT_STRIDE * PT_H)    // 27200 байт: цветной рисунок .pnt
#define PT_MONO  6800                  // чёрно-белая копия .bin — для Boot Logo и старые рисунки

static const char PT_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no"><title>Рисовалка</title><style>
*{box-sizing:border-box}html,body{height:100%;margin:0}
body{background:#111;color:#eee;font:15px sans-serif;display:flex;flex-direction:column;overscroll-behavior:none}
.row{background:#222;padding:4px 6px;display:flex;flex-wrap:wrap;gap:5px;align-items:center}
button{background:#333;color:#eee;border:1px solid #555;border-radius:8px;padding:7px 9px;font-size:14px}
button.on{background:#2a7;border-color:#2a7}
.sw{width:30px;height:30px;padding:0;border-radius:50%}.sw.on{outline:3px solid #2a7;outline-offset:1px}
#sz{flex:1;min-width:100px}#st{font-size:12px;color:#9a9}
#wrap{flex:1;overflow:auto}#c{display:block;image-rendering:pixelated;touch-action:none}
#gal{position:fixed;inset:0;background:#111;overflow:auto;display:none;padding:8px}
.th{display:inline-block;margin:4px;text-align:center;font-size:11px}
.th canvas{width:160px;height:85px;display:block;border:1px solid #555;image-rendering:pixelated}
</style></head><body>
<div class="row" id="tools"></div>
<div class="row" id="pal"></div>
<div class="row"><button id="sm">−</button><input id="sz" type="range" min="1" max="24" value="3"><button id="sp">+</button><b id="sv2">3</b>
<button id="zm">Лупа −</button><button id="zp">Лупа +</button></div>
<div class="row"><button id="un">↶</button><button id="re">↷</button><button id="cl">Очистить</button><button id="nw">Новый</button><button id="sv">Сохранить</button><button id="gb">Галерея</button><button id="png">PNG</button><span id="st"></span></div>
<div id="wrap"><canvas id="c" width="320" height="170"></canvas></div>
<div id="gal"><button id="gc">← Назад</button><div id="grid"></div><button id="gm">Ещё</button></div>
<script>
const W=320,H=170,$=i=>document.getElementById(i);
const P=['000000','ffffff','808080','c0c0c0','e53935','fb8c00','fdd835','7cb342','1b5e20','00acc1','1e88e5','283593','8e24aa','ec407a','795548','ffccaa'];
const RGB=P.map(h=>[0,2,4].map(i=>parseInt(h.substr(i,2),16)));
const T=[['pen','Кисть'],['er','Ластик'],['line','Линия'],['rect','Рамка'],['box','Прямоуг.'],['oval','Овал'],['fill','Заливка'],['pick','Пипетка'],['move','Двигать']];
let px=new Uint8Array(W*H),sent=px.slice(),tool='pen',col=1,size=3,zoom=3,undo=[],redo=[],down=false,x0=0,y0=0,lx=0,ly=0,base=null,busy=false;
const cv=$('c'),g=cv.getContext('2d'),im=g.createImageData(W,H);
function paint(ctx,data,img){for(let i=0;i<W*H;i++){const c=RGB[data[i]],o=i*4;img.data[o]=c[0];img.data[o+1]=c[1];img.data[o+2]=c[2];img.data[o+3]=255}ctx.putImageData(img,0,0)}
const show=()=>paint(g,px,im);
function zm(d){zoom=Math.max(1,Math.min(12,zoom+d));cv.style.width=W*zoom+'px';cv.style.height=H*zoom+'px'}
function dot(x,y,c){const r=size/2,a=Math.floor((size-1)/2);for(let j=0;j<size;j++)for(let i=0;i<size;i++){const dx=i+.5-r,dy=j+.5-r;if(size>2&&dx*dx+dy*dy>r*r)continue;const X=x-a+i,Y=y-a+j;if(X>=0&&Y>=0&&X<W&&Y<H)px[Y*W+X]=c}}
function line(a,b,c,d,k){const n=Math.max(Math.abs(c-a),Math.abs(d-b),1);for(let i=0;i<=n;i++)dot(Math.round(a+(c-a)*i/n),Math.round(b+(d-b)*i/n),k)}
function shape(x,y){const a=Math.min(x0,x),b=Math.min(y0,y),c=Math.max(x0,x),d=Math.max(y0,y);
if(tool=='line')line(x0,y0,x,y,col);
if(tool=='rect'){line(a,b,c,b,col);line(c,b,c,d,col);line(c,d,a,d,col);line(a,d,a,b,col)}
if(tool=='box')for(let j=Math.max(b,0);j<=Math.min(d,H-1);j++)for(let i=Math.max(a,0);i<=Math.min(c,W-1);i++)px[j*W+i]=col;
if(tool=='oval'){let ox,oy;for(let i=0;i<=360;i+=2){const t=i*Math.PI/180,X=Math.round((a+c)/2+(c-a)/2*Math.cos(t)),Y=Math.round((b+d)/2+(d-b)/2*Math.sin(t));if(i)line(ox,oy,X,Y,col);ox=X;oy=Y}}}
function flood(x,y){const from=px[y*W+x];if(from==col)return;const s=[[x,y]];while(s.length){const[i,j]=s.pop();if(i<0||j<0||i>=W||j>=H||px[j*W+i]!=from)continue;px[j*W+i]=col;s.push([i+1,j],[i-1,j],[i,j+1],[i,j-1])}}
function keep(){undo.push(px.slice());if(undo.length>25)undo.shift();redo=[]}
function pos(e){const r=cv.getBoundingClientRect();return[Math.max(0,Math.min(W-1,Math.floor((e.clientX-r.left)*W/r.width))),Math.max(0,Math.min(H-1,Math.floor((e.clientY-r.top)*H/r.height)))]}
cv.onpointerdown=e=>{if(tool=='move')return;const[x,y]=pos(e);e.preventDefault();
if(tool=='pick'){setCol(px[y*W+x]);setTool('pen');return}
keep();if(tool=='fill'){flood(x,y);show();return}
down=true;cv.setPointerCapture(e.pointerId);x0=lx=x;y0=ly=y;base=px.slice();
if(tool=='pen'||tool=='er')dot(x,y,tool=='er'?0:col);else shape(x,y);show()};
cv.onpointermove=e=>{if(!down)return;const[x,y]=pos(e);if(tool=='pen'||tool=='er')line(lx,ly,x,y,tool=='er'?0:col);else{px.set(base);shape(x,y)}lx=x;ly=y;show()};
cv.onpointerup=cv.onpointercancel=()=>down=false;
function setTool(t){tool=t;for(const b of $('tools').children)b.classList.toggle('on',b.dataset.t==t);cv.style.touchAction=t=='move'?'auto':'none'}
function setCol(c){col=c;[...$('pal').children].forEach((b,i)=>b.classList.toggle('on',i==c))}
function setSize(v){size=Math.max(1,Math.min(24,v));$('sz').value=size;$('sv2').textContent=size}
for(const[t,n]of T){const b=document.createElement('button');b.textContent=n;b.dataset.t=t;b.onclick=()=>setTool(t);$('tools').appendChild(b)}
P.forEach((h,i)=>{const b=document.createElement('button');b.className='sw';b.style.background='#'+h;b.onclick=()=>{setCol(i);if(tool=='er')setTool('pen')};$('pal').appendChild(b)});
$('sz').oninput=e=>setSize(+e.target.value);$('sm').onclick=()=>setSize(size-1);$('sp').onclick=()=>setSize(size+1);
$('zm').onclick=()=>zm(-1);$('zp').onclick=()=>zm(1);
$('un').onclick=()=>{if(undo.length){redo.push(px.slice());px=undo.pop();show()}};
$('re').onclick=()=>{if(redo.length){undo.push(px.slice());px=redo.pop();show()}};
$('cl').onclick=()=>{keep();px.fill(0);show()};
// на устройство уходят только изменившиеся строки (показ на экране, это не сохранение)
function row(y){let s='';for(let x=0;x<W;x++)s+=px[y*W+x].toString(16);return s}
async function flush(){if(busy)return;const ys=[];for(let y=0;y<H&&ys.length<20;y++)for(let x=0;x<W;x++)if(px[y*W+x]!=sent[y*W+x]){ys.push(y);break}
if(!ys.length)return;busy=true;const snap=px.slice(),body=ys.map(y=>y+':'+row(y)).join('\n');
try{const r=await fetch('/px',{method:'POST',headers:{'Content-Type':'text/plain'},body});if(r.ok)for(const y of ys)sent.set(snap.subarray(y*W,y*W+W),y*W)}catch(e){}busy=false}
setInterval(flush,150);
async function drain(){for(let i=0;i<200;i++){while(busy)await new Promise(r=>setTimeout(r,20));if(px.every((v,k)=>v==sent[k]))return true;await flush()}return false}
function decode(b){const d=new Uint8Array(W*H);if(b.length==6800)for(let i=0;i<W*H;i++){const x=i%W,y=i/W|0;d[i]=(b[y*40+(x>>3)]>>(7-(x&7)))&1}else for(let i=0;i<W*H;i++)d[i]=i&1?b[i>>1]&15:b[i>>1]>>4;return d}
const get=async u=>new Uint8Array(await(await fetch(u)).arrayBuffer());
const post=async u=>{try{return(await fetch(u,{method:'POST'})).ok}catch(e){return false}};
let dirty=false;
async function load(){try{px=decode(await get('/state'));sent=px.slice();undo=[];redo=[];show()}catch(e){}}
async function info(){try{const t=(await(await fetch('/info')).text()).split('|');dirty=t[2]=='1';$('st').textContent=t[1]!='1'?'Нет SD':dirty?'Не сохранено':(t[0]||'Новый рисунок')}catch(e){$('st').textContent='Нет связи'}}
setInterval(info,1500);
$('sv').onclick=async()=>{if(!await drain()||!await post('/save'))alert('Не удалось сохранить');info()};
const leave=async()=>{await drain();await info();return!dirty||confirm('Рисунок не сохранён. Продолжить без сохранения?')};
$('nw').onclick=async()=>{if(await leave()&&await post('/new'))load()};
$('png').onclick=()=>{const a=document.createElement('a');a.href=cv.toDataURL('image/png');a.download='picture.png';a.click()};
let off=0;
async function more(){const r=await fetch('/list?off='+off+'&n=12'),names=(await r.text()).split('\n').filter(s=>s);off=+r.headers.get('X-Next')||off;$('gm').style.display=r.headers.get('X-More')=='1'?'':'none';
for(const n of names){const d=document.createElement('div'),c=document.createElement('canvas'),o=document.createElement('button'),x=document.createElement('button');d.className='th';c.width=W;c.height=H;o.textContent='Открыть';x.textContent='✕';d.append(c,n,document.createElement('br'),o,x);$('grid').appendChild(d);
const q='?f='+encodeURIComponent(n);o.onclick=async()=>{if(await leave()&&await post('/open'+q)){await load();$('gal').style.display='none'}};
x.onclick=async()=>{if(confirm('Удалить '+n+'?')&&await post('/del'+q))d.remove()};
try{const cx=c.getContext('2d');paint(cx,decode(await get('/pic'+q)),cx.createImageData(W,H))}catch(e){}}}
$('gb').onclick=()=>{$('grid').innerHTML='';off=0;$('gal').style.display='block';more()};
$('gm').onclick=more;$('gc').onclick=()=>$('gal').style.display='none';
setTool('pen');setCol(1);zm(0);show();load();info();
</script></body></html>
)rawliteral";

static WebServer ptServer(80);
static uint8_t* ptBuf = nullptr;            // 4 бита на пиксель, 16 цветов (27200 байт, PSRAM)
static bool ptRoutes = false, ptRunning = false, ptAp = false;
static bool ptSdOk = false;
static char ptName[32] = "";                 // текущий файл (пусто = ещё не сохранён)
static int  ptNextNum = 1;                   // номер для следующего нового рисунка
static bool ptDirty = false;                 // есть несохранённые правки
static bool ptRedraw = true, ptShowInfo = true;
static unsigned long ptDiscardUntil = 0, ptLastDraw = 0, ptMsgUntil = 0;
static const char* ptMsg = "";

// ---------- вспомогательное ----------
static bool ptValidName(const char* n) {      // только простые имена *.pnt / *.bin, без папок
  size_t l = strlen(n);
  if (l < 5 || l > 31 || n[0] == '.') return false;
  for (size_t i = 0; i < l; i++) {
    char c = n[i];
    bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-';
    if (!ok) return false;
  }
  return strcasecmp(n + l - 4, ".pnt") == 0 || strcasecmp(n + l - 4, ".bin") == 0;
}
static void ptTwin(const char* name, const char* ext, char* out) {   // то же имя с другим расширением
  snprintf(out, 64, "%s/%.*s%s", PT_DIR, (int)strlen(name) - 4, name, ext);
}

static void ptMakePath(char* out, size_t n, const char* name) {
  snprintf(out, n, "%s/%s", PT_DIR, name);
}

static void ptScanNext() {                    // ищем максимальный номер pic_NNNN.bin
  ptNextNum = 1;
  File dir = SD.open(PT_DIR);
  if (!dir) return;
  if (dir.isDirectory()) {
    File f;
    while ((f = dir.openNextFile())) {
      const char* nm = strrchr(f.name(), '/');
      nm = nm ? nm + 1 : f.name();
      if (strncmp(nm, "pic_", 4) == 0) {
        int num = atoi(nm + 4);
        if (num >= ptNextNum) ptNextNum = num + 1;
      }
      f.close();
    }
  }
  dir.close();
}

static bool ptSave() {                        // только по кнопке «Сохранить» — автосохранения нет
  if (!ptSdOk || !ptBuf) return false;
  char nm[32], path[64];
  if (ptName[0]) snprintf(nm, sizeof(nm), "%.*s.pnt", (int)strlen(ptName) - 4, ptName);
  else {
    for (int guard = 0; guard < 200; guard++) {
      snprintf(nm, sizeof(nm), "pic_%04d.pnt", ptNextNum);
      ptMakePath(path, sizeof(path), nm);
      char mono[64]; ptTwin(nm, ".bin", mono);
      if (!SD.exists(path) && !SD.exists(mono)) break;
      ptNextNum++;
    }
  }
  ptMakePath(path, sizeof(path), nm);
  File f = SD.open(path, FILE_WRITE);
  if (!f) return false;
  size_t w = f.write(ptBuf, PT_BYTES);
  f.close();
  if (w != PT_BYTES) return false;
  ptTwin(nm, ".bin", path);                   // копия для Boot Logo: всё, что не чёрное, — «чернила»
  f = SD.open(path, FILE_WRITE);
  if (f) {
    for (int y = 0; y < PT_H; y++) {
      uint8_t row[PT_W / 8] = {0};
      for (int x = 0; x < PT_W; x++) {
        const uint8_t b = ptBuf[y * PT_STRIDE + x / 2];
        if ((x & 1) ? (b & 15) : (b >> 4)) row[x >> 3] |= 0x80 >> (x & 7);
      }
      f.write(row, sizeof(row));
    }
    f.close();
  }
  if (!ptName[0]) ptNextNum++;
  strcpy(ptName, nm);
  ptDirty = false;
  return true;
}

// ---------- HTTP ----------
static void ptTouchClient() {                  // страница открыта — показываем рисунок на экране
  if (ptShowInfo) { ptShowInfo = false; ptRedraw = true; }
}

static void ptHandleRoot() {
  ptTouchClient();
  ptServer.send_P(200, "text/html; charset=utf-8", PT_PAGE);
}

static void ptHandleState() {
  ptTouchClient();
  ptServer.sendHeader("Cache-Control", "no-store");
  ptServer.setContentLength(PT_BYTES);
  ptServer.send(200, "application/octet-stream", "");
  ptServer.sendContent((const char*)ptBuf, PT_BYTES);
}

static void ptHandleInfo() {
  String s = ptName;
  s += '|'; s += ptSdOk ? '1' : '0';
  s += '|'; s += ptDirty ? '1' : '0';
  s += '|'; s += whiteTheme ? '1' : '0';       // тема: страница рисует холст в тех же цветах
  ptServer.sendHeader("Cache-Control", "no-store");
  ptServer.send(200, "text/plain", s);
}

static void ptHandlePx() {                     // тело: строки "y:320 шестнадцатеричных цифр"
  if (!ptBuf) { ptServer.send(500, "text/plain", "no mem"); return; }
  const String& b = ptServer.arg("plain");
  const char* p = b.c_str();
  while (*p) {
    char* e;
    const long y = strtol(p, &e, 10);
    if (e == p || *e != ':' || y < 0 || y >= PT_H) break;
    p = e + 1;
    int x = 0;
    for (; x < PT_W && isxdigit((unsigned char)*p); x++, p++) {
      const uint8_t v = *p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10;
      uint8_t& c = ptBuf[y * PT_STRIDE + x / 2];
      c = (x & 1) ? (uint8_t)((c & 0xF0) | v) : (uint8_t)((c & 0x0F) | (v << 4));
    }
    ptDirty = true; ptRedraw = true;
    while (*p == '\n' || *p == '\r') p++;
  }
  ptServer.send(200, "text/plain", "ok");
}

static void ptHandleNew() {                    // чистый рисунок (страница сама спрашивает про несохранённое)
  if (ptBuf) memset(ptBuf, 0, PT_BYTES);
  ptName[0] = 0; ptDirty = false; ptRedraw = true;
  ptServer.send(200, "text/plain", "ok");
}

static void ptHandleSave() {
  bool ok = ptSave();
  if (ok) { ptMsg = "SAVED"; ptMsgUntil = millis() + 1200; ptRedraw = true; }
  ptServer.send(ok ? 200 : 500, "text/plain", ok ? "OK" : "ERR");
}

static void ptHandleList() {                   // ?off=N&n=K
  String out;
  bool more = false;
  int idx = 0, off = ptServer.arg("off").toInt(), n = ptServer.arg("n").toInt(), got = 0;
  if (n <= 0 || n > 40) n = 12;
  if (ptSdOk) {
    File dir = SD.open(PT_DIR);
    if (dir && dir.isDirectory()) {
      File f;
      while ((f = dir.openNextFile())) {
        const char* nm = strrchr(f.name(), '/');
        nm = nm ? nm + 1 : f.name();
        bool show = !f.isDirectory() && ptValidName(nm);
        if (show) {
          const bool mono = strcasecmp(nm + strlen(nm) - 4, ".bin") == 0;
          if (f.size() != (mono ? PT_MONO : PT_BYTES)) show = false;
          else if (mono) { char twin[64]; ptTwin(nm, ".pnt", twin); show = !SD.exists(twin); }   // копии не дублируем
        }
        if (show) {
          if (idx >= off) {
            if (got < n) { out += nm; out += '\n'; got++; }
            else { more = true; f.close(); break; }
          }
          idx++;
        }
        f.close();
      }
    }
    if (dir) dir.close();
  }
  ptServer.sendHeader("X-More", more ? "1" : "0");
  ptServer.sendHeader("X-Next", String(off + got));
  ptServer.send(200, "text/plain", out);
}

// открыть файл рисунка с проверкой имени и размера
static bool ptOpenArg(File& fl, String& f) {
  f = ptServer.arg("f");
  char path[64];
  if (!ptSdOk || !ptValidName(f.c_str())) return false;
  ptMakePath(path, sizeof(path), f.c_str());
  fl = SD.open(path);
  if (!fl) return false;
  if (fl.size() != PT_BYTES && fl.size() != PT_MONO) { fl.close(); return false; }
  return true;
}

static void ptHandlePic() {                    // сырые байты (для превью)
  File fl; String f;
  if (!ptOpenArg(fl, f)) { ptServer.send(404, "text/plain", "none"); return; }
  size_t left = fl.size();
  ptServer.setContentLength(left);
  ptServer.send(200, "application/octet-stream", "");
  uint8_t tmp[512];
  while (left) {
    const int r = fl.read(tmp, left < sizeof(tmp) ? left : sizeof(tmp));
    if (r <= 0) break;
    ptServer.sendContent((const char*)tmp, r);
    left -= r;
  }
  fl.close();
}

static void ptHandleOpen() {
  File fl; String f;
  if (!ptBuf || !ptOpenArg(fl, f)) { ptServer.send(404, "text/plain", "none"); return; }
  if (fl.size() == PT_BYTES) fl.read(ptBuf, PT_BYTES);
  else {                                        // старый чёрно-белый: чернила становятся белым цветом
    memset(ptBuf, 0, PT_BYTES);
    for (int y = 0; y < PT_H; y++) {
      uint8_t row[PT_W / 8];
      fl.read(row, sizeof(row));
      for (int x = 0; x < PT_W; x++) if (row[x >> 3] & (0x80 >> (x & 7))) ptBuf[y * PT_STRIDE + x / 2] |= (x & 1) ? 0x01 : 0x10;
    }
  }
  fl.close();
  strncpy(ptName, f.c_str(), sizeof(ptName) - 1);
  ptName[sizeof(ptName) - 1] = 0;
  ptDirty = false; ptRedraw = true;
  ptServer.send(200, "text/plain", "ok");
}

static void ptHandleDel() {                    // удаляет и цветной файл, и его копию
  String f = ptServer.arg("f");
  if (!ptSdOk || !ptValidName(f.c_str())) { ptServer.send(400, "text/plain", "bad"); return; }
  char a[64], b[64];
  ptTwin(f.c_str(), ".pnt", a); ptTwin(f.c_str(), ".bin", b);
  bool ok = SD.remove(a);
  ok = SD.remove(b) || ok;
  if (ok && ptName[0] && strncmp(f.c_str(), ptName, strlen(f.c_str()) - 3) == 0) { ptName[0] = 0; ptDirty = true; }
  ptServer.send(ok ? 200 : 500, "text/plain", ok ? "ok" : "err");
}

// ---------- Wi-Fi / сервер ----------
static void ptStartServer() {
  if (ptRunning) return;
  ptAp = wifiApAcquire(WAP_PAINT);              // точка уже раздаётся (веб-пульт)? — не перезапускаем, Wi-Fi не падает
  if (!ptAp) {                                  // нет памяти / точка не поднялась: рисовать на устройстве можно, сервера нет
    ptMsg = wifiApErr; ptMsgUntil = millis() + 4000; ptRedraw = true;
    return;
  }
  wrHttpPause();                                // порт 80 отдаём Paint; веб-пульт вернётся при выходе
  if (!ptRoutes) {
    ptServer.on("/", HTTP_GET, ptHandleRoot);
    ptServer.on("/state", HTTP_GET, ptHandleState);
    ptServer.on("/info", HTTP_GET, ptHandleInfo);
    ptServer.on("/px", HTTP_POST, ptHandlePx);
    ptServer.on("/new", HTTP_POST, ptHandleNew);
    ptServer.on("/save", HTTP_POST, ptHandleSave);
    ptServer.on("/list", HTTP_GET, ptHandleList);
    ptServer.on("/pic", HTTP_GET, ptHandlePic);
    ptServer.on("/open", HTTP_POST, ptHandleOpen);
    ptServer.on("/del", HTTP_POST, ptHandleDel);
    ptServer.onNotFound([]() { wifiCaptiveReply(ptServer); });
    ptRoutes = true;
  }
  ptServer.begin();
  ptRunning = true;
}

static void ptStopServer() {
  if (!ptRunning) { if (ptAp) { wifiApRelease(WAP_PAINT); ptAp = false; } return; }
  ptServer.stop();
  ptRunning = false;
  wrHttpResume();                               // вернуть порт веб-пульту, если он включён
  wifiApRelease(WAP_PAINT);                     // гасит точку, только если ей больше никто не пользуется; STA не трогаем
  ptAp = false;
}

// ---------- экран ----------
// Цвета по теме: тёмная — белое на чёрном, светлая — чёрное на белом
static inline uint16_t ptFg() { return whiteTheme ? BLACK : WHITE; }
static inline uint16_t ptBg() { return whiteTheme ? WHITE : BLACK; }

static void ptDrawInfo() {
  uiRefreshPalette();
  uiClear();
  uiHeader("PAINT", uiP.accent);
  {                                              // плашка SD после заголовка
    const char* st = ptSdOk ? "SD OK" : "NO SD";
    const int w = (int)trLen(trs(st)) * 6 + 14;
    const int px = UI_PAD + uiTextW2("PAINT") + 14;
    display.fillRoundRect(px, 4, w, 15, 6, ptSdOk ? uiP.ok : uiP.bad);
    uiText(px + 7, 7, st, uiP.bg);
  }
  char b[48];
  uiCard(UI_PAD, UI_BODY_Y + 2, UI_W - 2 * UI_PAD, 50, false, uiP.line);
  uiText(UI_PAD + 10, UI_BODY_Y + 12, "WiFi:", uiP.dim);
  uiText2(UI_PAD + 70, UI_BODY_Y + 8, WiFi.status() == WL_CONNECTED ? WiFi.SSID().c_str() : "-", uiP.fg);
  uiText(UI_PAD + 10, UI_BODY_Y + 34, "IP:", uiP.dim);
  uiText2(UI_PAD + 70, UI_BODY_Y + 30, WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString().c_str() : "-", uiP.accent2);
  if (!ptRunning) {                                       // точка не поднялась (нет памяти и т.п.) — причина на экране
    uiText2C(UI_W / 2, UI_BODY_Y + 66, "WiFi start failed", uiP.bad);
    uiTextC(UI_W / 2, UI_BODY_Y + 92, wifiApErr[0] ? wifiApErr : "?", uiP.bad);
  } else {
    uiText(UI_PAD + 4, UI_BODY_Y + 62, "Open in browser:", uiP.dim);
    snprintf(b, sizeof(b), "http://%s", WiFi.localIP().toString().c_str());
    display.fillRoundRect(UI_PAD, UI_BODY_Y + 76, UI_W - 2 * UI_PAD, 26, 7, uiP.panel);
    display.drawRoundRect(UI_PAD, UI_BODY_Y + 76, UI_W - 2 * UI_PAD, 26, 7, uiP.accent);
    uiText2C(UI_W / 2, UI_BODY_Y + 81, b, uiP.accent2);
  }
  uiFooter(trL("OK:СОХР  ВВЕРХ:СКРЫТЬ  ->:QR  BACK", "OK:SAVE  UP:HIDE  ->:QR  BACK"));
  display.display();
}

static void ptDrawCanvas() {
  uiRefreshPalette();
  const uint16_t fg = ptFg(), bg = ptBg();
  static const uint16_t PAL[16] = {
    C565(0,0,0), C565(255,255,255), C565(128,128,128), C565(192,192,192), C565(229,57,53), C565(251,140,0), C565(253,216,53), C565(124,179,66),
    C565(27,94,32), C565(0,172,193), C565(30,136,229), C565(40,53,147), C565(142,36,170), C565(236,64,122), C565(121,85,72), C565(255,204,170)};
  display.setMonoMap(false, 0xFFFF, 0x0000);         // цвета рисунка темой не подменяются
  for (int y = 0; ptBuf && y < PT_H; y++) {
    const uint8_t* row = ptBuf + y * PT_STRIDE;
    int x0 = 0, cur = row[0] >> 4;
    for (int x = 1; x <= PT_W; x++) {
      const int c = x < PT_W ? ((x & 1) ? (row[x / 2] & 15) : (row[x / 2] >> 4)) : -1;
      if (c != cur) { display.drawFastHLine(x0, y, x - x0, PAL[cur]); x0 = x; cur = c; }
    }
  }
  if (millis() < ptMsgUntil) {                       // короткая плашка поверх рисунка
    int w = strlen(ptMsg) * 6 + 10;
    display.fillRect(0, PT_H - 14, w, 14, bg);
    display.drawRect(0, PT_H - 14, w, 14, fg);
    display.setTextSize(1);
    display.setTextColor(fg);
    display.setCursor(5, PT_H - 11);
    display.print(ptMsg);
  }
  display.display();
}

// ---------- точки входа ----------
void initPaint() {
  if (!ptBuf) ptBuf = (uint8_t*)ps_malloc(PT_BYTES);
  if (ptBuf) memset(ptBuf, 0, PT_BYTES);
  ptName[0] = 0;
  ptDirty = false;
  ptShowInfo = true;
  ptRedraw = true;
  ptMsgUntil = 0;
  ptSdOk = fmSdMount();
  if (ptSdOk) {
    fmMkdirs(SD, PT_DIR);
    ptScanNext();
  }
  ptStartServer();
}

void paintExit() {                             // вызывается из changeState() при выходе
  ptStopServer();
  fmSdUnmount();
  ptSdOk = false;
}

void runPaint() {
  if (ptRunning) ptServer.handleClient();
  unsigned long now = millis();

  if (now - lastButtonPress > DEBOUNCE_DELAY) {
    if (digitalRead(PIN_BTN_BACK) == LOW) {
      lastButtonPress = now;
      if (ptDirty && now >= ptDiscardUntil) {  // не сохранено — выход со второго нажатия
        ptDiscardUntil = now + 2000;
        ptMsg = "NOT SAVED! BACK AGAIN"; ptMsgUntil = now + 2000;
        ptShowInfo = false; ptRedraw = true;
        return;
      }
      changeState(APPS_MENU);
      return;
    }
    if (digitalRead(PIN_BTN_UP) == LOW) {
      lastButtonPress = now;
      ptShowInfo = !ptShowInfo;
      ptRedraw = true;
    }
    if (digitalRead(PIN_BTN_OK) == LOW) {
      lastButtonPress = now;
      if (!ptSdOk) {                           // карту могли вставить позже
        ptSdOk = fmSdMount();
        if (ptSdOk) { fmMkdirs(SD, PT_DIR); ptScanNext(); }
      }
      if (!ptSdOk) ptMsg = "NO SD";
      else if (ptSave()) ptMsg = "SAVED";
      else ptMsg = "SAVE ERR";
      ptMsgUntil = now + 1200;
      ptRedraw = true;
    }
  }

  if (ptMsgUntil && now >= ptMsgUntil) { ptMsgUntil = 0; ptRedraw = true; }

  if (snlQrToggle()) ptRedraw = true;

  if (ptRedraw && now - ptLastDraw >= 30) {
    ptRedraw = false;
    ptLastDraw = now;
    if (snlQrOn && ptRunning && WiFi.status() == WL_CONNECTED) {
      uiRefreshPalette();
      snlQrDraw(("http://" + WiFi.localIP().toString()).c_str());
    }
    else if (ptShowInfo) ptDrawInfo(); else ptDrawCanvas();
  }
}

#endif
