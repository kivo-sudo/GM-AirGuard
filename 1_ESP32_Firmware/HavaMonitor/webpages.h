// Web UI pages for the ESP32 gas monitor.
// Kept in a header (not the .ino) on purpose: Arduino's sketch preprocessor
// (prototype generation) chokes on huge multi-line raw strings inside .ino
// files and corrupts them ("'async function' does not name a type").
// Headers are compiled by g++ directly, which handles raw strings fine.
#pragma once

// ============================== shared CSS ==============================
// "Aurora Glass" theme: layered gradients, frosted cards, soft glow.
// All legacy class names (.pill .chip .card .tab .banner ...) are kept so the
// existing JS keeps working; the visual layer is completely new.
static const char APP_CSS[] = R"CSS(
:root{--bg:#05080f;--bg2:#0a101d;--card:#0f172a;--card2:#0b1220;--glass:rgba(255,255,255,.045);--line:rgba(148,180,255,.14);--line2:rgba(148,180,255,.08);--txt:#eef4ff;--mut:#8ea3c7;--acc:#38e8ff;--acc2:#8b5cf6;--acc3:#22c55e;--ok:#34d399;--warn:#fbbf24;--alm:#fb7185;--r:22px;--r2:14px;--sh:0 24px 70px -28px rgba(0,0,0,.85),inset 0 1px 0 rgba(255,255,255,.06);--tr:.24s cubic-bezier(.2,.8,.2,1);--font:ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,Inter,Arial,sans-serif;--mono:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
[data-theme="light"]{--bg:#eef4ff;--bg2:#ffffff;--card:rgba(255,255,255,.86);--card2:rgba(248,251,255,.96);--glass:rgba(2,32,71,.04);--line:rgba(20,60,120,.14);--line2:rgba(20,60,120,.08);--txt:#0b1730;--mut:#5a6b8c;--acc:#0891b2;--acc2:#7c3aed;--acc3:#16a34a;--ok:#059669;--warn:#d97706;--alm:#e11d48;--sh:0 20px 50px -28px rgba(13,27,51,.28),inset 0 1px 0 rgba(255,255,255,.8)}
*{box-sizing:border-box}
html{scroll-behavior:smooth}
body{margin:0;color:var(--txt);font-family:var(--font);background:var(--bg);min-height:100vh;overflow-x:hidden;-webkit-font-smoothing:antialiased;transition:background var(--tr),color var(--tr)}
body::before{content:"";position:fixed;inset:-20%;z-index:-2;background:radial-gradient(1000px 420px at 10% 0%,rgba(56,232,255,.16),transparent 60%),radial-gradient(900px 400px at 92% 0%,rgba(139,92,246,.16),transparent 60%),radial-gradient(800px 600px at 50% 110%,rgba(34,197,94,.09),transparent 60%);animation:drift 24s ease-in-out infinite alternate}
[data-theme="light"] body::before{background:radial-gradient(1000px 420px at 10% 0%,rgba(8,145,178,.10),transparent 60%),radial-gradient(900px 400px at 92% 0%,rgba(124,58,237,.10),transparent 60%),radial-gradient(800px 600px at 50% 110%,rgba(22,163,74,.06),transparent 60%)}
body::after{content:"";position:fixed;inset:0;z-index:-1;pointer-events:none;opacity:.55;background-image:linear-gradient(rgba(148,180,255,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(148,180,255,.04) 1px,transparent 1px);background-size:52px 52px;mask-image:radial-gradient(ellipse at 50% 0%,#000 20%,transparent 72%);-webkit-mask-image:radial-gradient(ellipse at 50% 0%,#000 20%,transparent 72%)}
@keyframes drift{to{transform:translate3d(2%,1%,0) scale(1.04)}}
@keyframes rise{from{opacity:0;transform:translateY(12px)}}
@keyframes blink{50%{opacity:.55}}
@keyframes pulse{50%{opacity:.35}}
@keyframes spin{to{transform:rotate(360deg)}}
/* ---------- topbar ---------- */
header.topbar{position:sticky;top:0;z-index:60;display:flex;align-items:center;gap:10px;flex-wrap:wrap;padding:12px 18px;background:rgba(5,8,15,.72);backdrop-filter:blur(22px) saturate(1.45);-webkit-backdrop-filter:blur(22px) saturate(1.45);border-bottom:1px solid var(--line)}
[data-theme="light"] header.topbar{background:rgba(255,255,255,.74)}
@supports not (backdrop-filter:blur(1px)){header.topbar{background:var(--bg2)}}
.brand{display:flex;align-items:center;gap:11px;min-width:0}
.logo{width:38px;height:38px;flex:none;border-radius:13px;display:grid;place-items:center;background:linear-gradient(135deg,var(--acc),var(--acc2));box-shadow:0 0 26px -6px var(--acc);position:relative;overflow:hidden}
.logo::after{content:"";position:absolute;inset:0;background:radial-gradient(circle at 28% 18%,rgba(255,255,255,.75),transparent 46%);opacity:.7}
.logo svg{width:20px;height:20px;position:relative;z-index:1;stroke:#04141c;fill:none;stroke-width:2.2;stroke-linecap:round;stroke-linejoin:round}
.brandtxt{display:flex;flex-direction:column;min-width:0;line-height:1.1}
header.topbar h1{margin:0;font-size:17px;font-weight:850;letter-spacing:-.015em;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:30vw}
.brandtxt small{font-size:10px;color:var(--mut);font-weight:750;letter-spacing:.16em;text-transform:uppercase;margin-top:2px}
.pill{padding:7px 14px;border-radius:999px;font-weight:850;font-size:11.5px;letter-spacing:.08em;text-transform:uppercase;border:1px solid transparent;display:inline-flex;align-items:center;gap:7px;white-space:nowrap}
.pill::before{content:"";width:7px;height:7px;border-radius:50%;background:currentColor;box-shadow:0 0 10px currentColor}
.pill.OK{color:var(--ok);background:rgba(52,211,153,.10);border-color:rgba(52,211,153,.35)}
.pill.WARN{color:var(--warn);background:rgba(251,191,36,.10);border-color:rgba(251,191,36,.38)}
.pill.ALARM{color:var(--alm);background:rgba(251,113,133,.13);border-color:rgba(251,113,133,.5);animation:blink 1s infinite;box-shadow:0 0 22px -4px var(--alm)}
.chip{padding:7px 13px;border-radius:999px;font-weight:850;font-size:11.5px;letter-spacing:.04em;border:1px solid var(--line);color:var(--txt);background:var(--glass);white-space:nowrap}
.chip.ok{border-color:rgba(52,211,153,.4);color:var(--ok);background:rgba(52,211,153,.08)}
.chip.warn{border-color:rgba(251,191,36,.42);color:var(--warn);background:rgba(251,191,36,.08)}
.chip.alm{border-color:rgba(251,113,133,.5);color:var(--alm);background:rgba(251,113,133,.1);animation:blink 1s infinite}
.livedot{display:inline-flex;align-items:center;gap:6px;font-size:11.5px;font-weight:800;color:var(--mut);text-transform:uppercase;letter-spacing:.08em}
.livedot i{width:8px;height:8px;border-radius:50%;background:var(--ok);box-shadow:0 0 12px var(--ok);animation:pulse 1.6s infinite}
.hmeta{color:var(--mut);font-size:12px;font-weight:650;font-variant-numeric:tabular-nums}
.toplinks{display:flex;gap:2px;flex-wrap:wrap;max-width:100%;overflow-x:auto;scrollbar-width:none;padding:4px;background:var(--glass);border:1px solid var(--line2);border-radius:999px}
.toplinks::-webkit-scrollbar{display:none}
.toplinks a{color:var(--mut);text-decoration:none;font-size:12.5px;font-weight:750;padding:7px 12px;border-radius:999px;white-space:nowrap;transition:color var(--tr),background var(--tr)}
.toplinks a:hover{color:var(--txt);background:rgba(255,255,255,.06)}
[data-theme="light"] .toplinks a:hover{background:rgba(2,32,71,.05)}
.topact{margin-left:auto;display:flex;gap:7px;align-items:center;flex-wrap:wrap}
/* ---------- layout ---------- */
main{max-width:1280px;margin:0 auto;padding:20px 18px 8px;display:grid;gap:16px;grid-template-columns:repeat(auto-fit,minmax(330px,1fr))}
.card{background:linear-gradient(165deg,var(--card),var(--card2));border:1px solid var(--line);border-radius:var(--r);padding:18px;min-width:0;box-shadow:var(--sh);position:relative;overflow:hidden;animation:rise .5s ease both;transition:transform var(--tr),border-color var(--tr)}
.card:hover{transform:translateY(-2px);border-color:rgba(148,180,255,.22)}
[data-theme="light"] .card:hover{border-color:rgba(20,60,120,.2)}
.card::before{content:"";position:absolute;inset:0 0 auto;height:1px;background:linear-gradient(90deg,transparent,rgba(255,255,255,.28),transparent);opacity:.55;pointer-events:none}
.card::after{content:"";position:absolute;width:190px;height:190px;right:-80px;top:-100px;background:radial-gradient(circle,rgba(56,232,255,.14),transparent 68%);pointer-events:none}
.card h2{margin:0;font-size:11.5px;color:var(--mut);text-transform:uppercase;letter-spacing:.14em;display:flex;align-items:center;gap:8px;font-weight:850}
.card h2::before{content:"";width:7px;height:7px;border-radius:2px;background:var(--acc);box-shadow:0 0 10px var(--acc)}
.cardhead{display:flex;align-items:flex-start;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-bottom:12px}
.eyebrow{font-size:10px;color:var(--mut);text-transform:uppercase;letter-spacing:.18em;font-weight:850;margin-bottom:4px}
.cardtitle{font-size:16px;font-weight:850;letter-spacing:-.01em}
.big{font-size:38px;font-weight:850;margin:4px 0;letter-spacing:-.035em;font-variant-numeric:tabular-nums}
.row{display:flex;justify-content:space-between;gap:12px;padding:7px 0;border-top:1px solid var(--line2);font-size:13.5px}
.row:first-of-type{border-top:0}
.row span:first-child{color:var(--mut);font-weight:650}
.row span:last-child{color:var(--txt);font-weight:750;text-align:right;word-break:break-word}
.mut{color:var(--mut);font-size:12.5px;line-height:1.5}
.hint{font-size:11.5px;color:var(--mut);line-height:1.5}
.mono{font-family:var(--mono);font-size:12px;letter-spacing:-.02em}
.small{font-size:11px}
/* ---------- hero ---------- */
.hero{grid-column:1/-1;display:grid;grid-template-columns:minmax(300px,430px) 1fr;gap:18px;padding:20px;border-radius:28px;background:radial-gradient(620px 280px at 0% 0%,rgba(56,232,255,.13),transparent 62%),radial-gradient(620px 280px at 100% 100%,rgba(139,92,246,.13),transparent 62%),linear-gradient(160deg,var(--card),var(--card2));border:1px solid var(--line);box-shadow:var(--sh);position:relative;overflow:hidden;animation:rise .5s ease both}
.hero::before{content:"";position:absolute;inset:0 0 auto;height:1px;background:linear-gradient(90deg,transparent,rgba(255,255,255,.3),transparent);opacity:.6}
.hero.st-ok{box-shadow:var(--sh),inset 0 0 90px rgba(52,211,153,.06)}
.hero.st-warn{box-shadow:var(--sh),inset 0 0 90px rgba(251,191,36,.09)}
.hero.st-alm{box-shadow:var(--sh),inset 0 0 110px rgba(251,113,133,.14)}
@media(max-width:820px){.hero{grid-template-columns:1fr;padding:16px;border-radius:24px}}
.hero-main{min-width:0}
.di-label{font-size:10px;color:var(--mut);text-transform:uppercase;letter-spacing:.18em;font-weight:850}
.di-wrap{display:flex;gap:16px;align-items:center;margin:8px 0 2px}
.di-ring{position:relative;width:150px;height:150px;flex:none}
.di-ring svg{width:150px;height:150px;transform:rotate(-90deg)}
.di-ring .trk{fill:none;stroke:var(--line);stroke-width:10;opacity:.75}
.di-ring .val{fill:none;stroke:var(--ok);stroke-width:10;stroke-linecap:round;transition:stroke-dashoffset .7s cubic-bezier(.2,.8,.2,1),stroke .3s ease;filter:drop-shadow(0 0 7px currentColor)}
.di-center{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;text-align:center}
.di-big{font-size:44px;font-weight:900;line-height:1;letter-spacing:-.05em;font-variant-numeric:tabular-nums}
.di-word{font-size:12px;font-weight:850;margin-top:4px;text-transform:uppercase;letter-spacing:.06em}
.di-side{min-width:0;flex:1}
.statusline{display:flex;align-items:center;gap:8px;font-size:15px;font-weight:850;letter-spacing:-.01em}
.statusline .sdot{width:9px;height:9px;border-radius:50%;background:var(--ok);box-shadow:0 0 12px var(--ok);animation:pulse 1.6s infinite}
.di-sub{font-size:12px;margin:6px 0 0}
.tiles{display:grid;grid-template-columns:1fr 1fr;gap:9px;margin-top:14px}
.tile{display:flex;gap:10px;align-items:center;background:var(--glass);border:1px solid var(--line2);border-radius:16px;padding:10px 11px;transition:transform var(--tr),border-color var(--tr),background var(--tr);min-width:0}
.tile:hover{transform:translateY(-2px);border-color:rgba(56,232,255,.35);background:rgba(56,232,255,.05)}
.tile .ico{width:34px;height:34px;border-radius:11px;display:grid;place-items:center;background:rgba(56,232,255,.1);color:var(--acc);flex:none;border:1px solid rgba(56,232,255,.16)}
.tile .ico svg{width:17px;height:17px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.tile .tv{font-size:14.5px;font-weight:850;letter-spacing:-.01em;line-height:1.15;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.tile .tl{font-size:10px;color:var(--mut);font-weight:800;text-transform:uppercase;letter-spacing:.1em;margin-top:2px}
@media(max-width:480px){.di-wrap{gap:12px}.di-ring,.di-ring svg{width:124px;height:124px}.di-big{font-size:37px}.tiles{grid-template-columns:1fr}}
.hero-chart{min-width:0;display:flex;flex-direction:column}
.hero-chart .cardhead{align-items:center}
/* ---------- charts ---------- */
.chart-wrap{position:relative;flex:1}
canvas{width:100%;background:rgba(2,8,20,.28);border:1px solid var(--line2);border-radius:16px;display:block;touch-action:pan-y}
[data-theme="light"] canvas{background:rgba(238,244,255,.5)}
#heroChart{height:236px}#mainChart{height:270px}
.tip{position:absolute;pointer-events:none;background:var(--txt);color:var(--bg);font-size:12px;font-weight:800;padding:7px 10px;border-radius:10px;white-space:nowrap;transform:translate(-50%,-118%);box-shadow:0 12px 30px rgba(0,0,0,.4);z-index:3}
.tip small{font-weight:650;opacity:.72}
.legend{display:flex;gap:6px;flex-wrap:wrap;margin:9px 0 2px}
.lg{display:inline-flex;align-items:center;gap:6px;font-size:11px;font-weight:800;color:var(--mut);background:var(--glass);border:1px solid var(--line2);border-radius:999px;padding:4px 10px;text-transform:uppercase;letter-spacing:.04em}
.lg i{width:9px;height:9px;border-radius:3px;display:inline-block;box-shadow:0 0 8px currentColor}
/* ---------- controls ---------- */
label{display:block;font-size:12px;color:var(--mut);margin:10px 0 5px;font-weight:750}
input,select,textarea{width:100%;padding:11px 12px;border-radius:12px;border:1px solid var(--line);background:rgba(2,8,20,.34);color:var(--txt);font-size:14px;font-family:var(--font);outline:none;transition:border-color var(--tr),box-shadow var(--tr),background var(--tr)}
[data-theme="light"] input,[data-theme="light"] select,[data-theme="light"] textarea{background:rgba(255,255,255,.8)}
input:focus,select:focus,textarea:focus{border-color:var(--acc);box-shadow:0 0 0 3px rgba(56,232,255,.16);background:rgba(2,8,20,.5)}
[data-theme="light"] input:focus,[data-theme="light"] select:focus,[data-theme="light"] textarea:focus{background:#fff}
input[type=checkbox],input[type=radio]{width:auto;accent-color:var(--acc)}
input[type=file]{padding:10px}
.btn{display:inline-flex;align-items:center;justify-content:center;gap:7px;padding:11px 18px;border-radius:13px;border:1px solid transparent;background:linear-gradient(135deg,var(--acc),var(--acc2));color:#03121a;font-weight:850;font-size:13.5px;cursor:pointer;text-decoration:none;margin:4px 4px 0 0;min-height:44px;transition:transform var(--tr),filter var(--tr),box-shadow var(--tr);box-shadow:0 10px 26px -12px rgba(56,232,255,.6)}
[data-theme="light"] .btn{color:#fff}
.btn:hover{filter:brightness(1.08);transform:translateY(-1px)}
.btn:active{transform:none}
.btn.ghost{background:var(--glass);color:var(--txt);border-color:var(--line);box-shadow:none}
.btn.ghost:hover{background:rgba(255,255,255,.08);border-color:rgba(148,180,255,.3)}
[data-theme="light"] .btn.ghost:hover{background:rgba(2,32,71,.05)}
.btn.danger{background:transparent;color:var(--alm);border-color:rgba(251,113,133,.45);box-shadow:none}
.btn.danger:hover{background:rgba(251,113,133,.08)}
.btn.sm{padding:7px 13px;min-height:0;font-size:12px;border-radius:10px}
.btn.icon{padding:9px 12px;min-height:0}
.btn.wide{width:100%;margin-top:10px}
.tabs{display:flex;gap:5px;flex-wrap:wrap;margin-bottom:9px}
.tab{padding:8px 13px;border-radius:999px;border:1px solid var(--line2);background:var(--glass);color:var(--mut);font-size:12px;font-weight:800;cursor:pointer;transition:all var(--tr);white-space:nowrap}
.tab:hover{border-color:rgba(56,232,255,.35);color:var(--txt)}
.tab.active{background:linear-gradient(135deg,var(--acc),var(--acc2));border-color:transparent;color:#03121a;font-weight:900;box-shadow:0 8px 22px -10px rgba(56,232,255,.7)}
[data-theme="light"] .tab.active{color:#fff}
.tab:disabled{opacity:.35;cursor:default}
.ranges .tab{font-size:11.5px;padding:6px 11px}
.banner{padding:11px 13px;border-radius:13px;margin-bottom:10px;font-size:12.5px;border:1px solid;line-height:1.5;background:var(--glass)}
.banner.err{background:rgba(251,113,133,.09);border-color:rgba(251,113,133,.45)}
.banner.warnb{background:rgba(251,191,36,.08);border-color:rgba(251,191,36,.4)}
.banner.info{background:rgba(56,232,255,.07);border-color:rgba(56,232,255,.35)}
.banner.okb{background:rgba(52,211,153,.08);border-color:rgba(52,211,153,.4)}
.steps{color:var(--mut);font-size:12.5px;line-height:1.55}
footer{text-align:center;color:var(--mut);font-size:11.5px;padding:22px 14px 30px;letter-spacing:.02em}
footer .mono{color:var(--mut)}
.hidden{display:none!important}
/* ---------- forms ---------- */
.formgrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:14px}
.fieldset{background:var(--glass);border:1px solid var(--line2);border-radius:18px;padding:14px}
.fieldset h3{margin:0 0 8px;font-size:11px;color:var(--acc);text-transform:uppercase;letter-spacing:.14em;font-weight:900}
.fieldset label:first-of-type{margin-top:0}
.inline{display:flex;gap:8px;align-items:center}
.inline>*{min-width:0}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.formactions{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin-top:14px;padding-top:14px;border-top:1px solid var(--line2)}
.switch{display:flex;align-items:center;gap:10px;cursor:pointer;font-size:13px;color:var(--txt);font-weight:700;margin:12px 0 0;user-select:none}
.switch input{position:absolute;opacity:0;width:1px;height:1px}
.switch .track{width:44px;height:26px;border-radius:999px;background:rgba(148,180,255,.18);border:1px solid var(--line);position:relative;transition:all var(--tr);flex:none}
.switch .track::after{content:"";position:absolute;top:2px;left:2px;width:20px;height:20px;border-radius:50%;background:var(--mut);transition:all var(--tr)}
.switch input:checked+.track{background:linear-gradient(135deg,var(--acc),var(--acc2));border-color:transparent;box-shadow:0 0 16px -4px var(--acc)}
.switch input:checked+.track::after{left:20px;background:#fff}
.switch input:focus-visible+.track{outline:2px solid var(--acc);outline-offset:2px}
/* ---------- status widgets ---------- */
.statrow{display:grid;grid-template-columns:1fr 1fr;gap:9px;margin-top:12px}
.stat{background:var(--glass);border:1px solid var(--line2);border-radius:14px;padding:11px 12px}
.stat .sl{font-size:10px;color:var(--mut);font-weight:850;text-transform:uppercase;letter-spacing:.1em}
.stat b{display:block;font-size:19px;font-weight:850;margin-top:3px;letter-spacing:-.02em}
.fwhero{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:8px}
.fwver{font-size:30px;font-weight:900;letter-spacing:-.04em;line-height:1.1}
.badge{display:inline-flex;align-items:center;gap:6px;padding:6px 11px;border-radius:999px;font-size:10.5px;font-weight:900;text-transform:uppercase;letter-spacing:.08em;border:1px solid var(--line);color:var(--mut);background:var(--glass);white-space:nowrap}
.badge.ok{color:var(--ok);border-color:rgba(52,211,153,.4);background:rgba(52,211,153,.08)}
.badge.warn{color:var(--warn);border-color:rgba(251,191,36,.4);background:rgba(251,191,36,.08)}
.badge.alm{color:var(--alm);border-color:rgba(251,113,133,.5);background:rgba(251,113,133,.1);animation:blink 1s infinite}
.fw-actions{display:flex;flex-wrap:wrap;gap:2px;margin-top:10px}
.ctrlgrid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.ctrlgrid .btn{margin:0;width:100%}
@media(max-width:480px){.ctrlgrid,.statrow{grid-template-columns:1fr}}
/* ---------- setup wizard ---------- */
.wizwrap{grid-template-columns:1fr;max-width:760px}
.wizcard{padding:20px}
.wiz-head{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-bottom:6px}
.wiz-progress{height:6px;border-radius:999px;background:var(--line2);overflow:hidden;margin:10px 0 16px}
.wiz-progress i{display:block;height:100%;width:16.6%;border-radius:999px;background:linear-gradient(90deg,var(--acc),var(--acc2));transition:width .35s cubic-bezier(.2,.8,.2,1);box-shadow:0 0 16px var(--acc)}
.steps-bar{display:flex;gap:5px;align-items:center;margin:4px 0 14px;overflow-x:auto;padding-bottom:2px}
.dot{width:30px;height:30px;flex:none;border-radius:50%;border:1px solid var(--line);display:flex;align-items:center;justify-content:center;color:var(--mut);font-size:12px;font-weight:850;transition:all var(--tr);background:var(--glass)}
.dot.active{background:linear-gradient(135deg,var(--acc),var(--acc2));color:#03121a;border-color:transparent;box-shadow:0 0 16px -3px var(--acc)}
[data-theme="light"] .dot.active{color:#fff}
.dot.done{background:rgba(52,211,153,.14);color:var(--ok);border-color:rgba(52,211,153,.45)}
.sline{flex:1;height:2px;background:var(--line);min-width:8px;border-radius:2px}
.steplabel{font-size:10.5px;color:var(--mut);margin-bottom:4px;font-weight:850;text-transform:uppercase;letter-spacing:.12em}
.step h2{font-size:22px;color:var(--txt);text-transform:none;letter-spacing:-.025em;margin:0 0 8px;font-weight:900}
.step h2::before{display:none}
.wizgrid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
@media(max-width:560px){.wizgrid{grid-template-columns:1fr}}
.livegrid{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin-top:10px}
@media(max-width:560px){.livegrid{grid-template-columns:1fr 1fr}}
.livegrid .stat b{font-size:16px}
/* ---------- lcd editor ---------- */
.lcdprev{font-family:var(--mono);background:#02120a;color:#4ade80;border-radius:14px;padding:14px;font-size:14px;line-height:1.6;white-space:pre;overflow-x:auto;border:1px solid rgba(74,222,128,.25);box-shadow:inset 0 0 28px rgba(34,197,94,.13),0 10px 30px -20px #000}
.tokbtn{margin:2px 4px 2px 0}.wip{border-style:dashed}
/* ---------- view / layout editor ---------- */
.seg{display:flex;background:var(--glass);border:1px solid var(--line2);border-radius:14px;padding:4px;gap:4px}
.seg button{flex:1;border:0;background:transparent;color:var(--mut);font-weight:800;font-size:12px;padding:9px;border-radius:10px;cursor:pointer;transition:all var(--tr)}
.seg button.on{background:linear-gradient(135deg,var(--acc),var(--acc2));color:#03121a}
[data-theme="light"] .seg button.on{color:#fff}
.accrow{display:flex;gap:9px;margin-top:9px;flex-wrap:wrap}
.acc-dot{width:30px;height:30px;border-radius:50%;border:2px solid transparent;cursor:pointer;transition:transform var(--tr),box-shadow var(--tr)}
.acc-dot:hover{transform:scale(1.12)}.acc-dot.on{border-color:#fff;box-shadow:0 0 0 2px var(--acc),0 0 16px var(--acc)}
.lay-row{display:flex;align-items:center;gap:8px;padding:8px 9px;border:1px solid var(--line2);border-radius:12px;margin-top:7px;background:var(--glass)}
.lay-row .nm{flex:1;font-size:12.5px;font-weight:750;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.lay-row .mv{border:1px solid var(--line);background:transparent;color:var(--txt);border-radius:8px;width:30px;height:30px;cursor:pointer;font-size:14px;line-height:1}
.lay-row.off{opacity:.5}
/* ---------- toast ---------- */
#toasts{position:fixed;left:50%;transform:translateX(-50%);bottom:16px;z-index:99;display:flex;flex-direction:column;gap:8px;width:min(430px,calc(100vw - 28px))}
.toast{background:rgba(10,16,29,.92);color:var(--txt);border:1px solid var(--line);border-radius:14px;padding:12px 15px;font-size:13px;font-weight:750;box-shadow:0 20px 50px -16px rgba(0,0,0,.7);animation:tin .3s ease;backdrop-filter:blur(18px)}
[data-theme="light"] .toast{background:rgba(255,255,255,.95)}
.toast.ok{background:linear-gradient(135deg,var(--ok),#10b981);color:#03140c;border-color:transparent}
.toast.err{background:linear-gradient(135deg,var(--alm),#e11d48);color:#fff;border-color:transparent}
@keyframes tin{from{opacity:0;transform:translateY(12px)}}
details{margin-top:8px;border:1px solid var(--line2);border-radius:13px;padding:8px 12px;background:var(--glass)}
details summary{cursor:pointer;color:var(--mut);font-size:12.5px;font-weight:800;min-height:32px;display:flex;align-items:center}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
::-webkit-scrollbar{height:8px;width:10px}
::-webkit-scrollbar-thumb{background:var(--line);border-radius:8px}
@media(max-width:560px){header.topbar h1{max-width:42vw}.big{font-size:31px}.di-big{font-size:37px}main{padding:14px 12px}header.topbar{padding:10px 12px}.brandtxt small{display:none}}
@media(prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important;scroll-behavior:auto!important}}
/* ---------- OTA page ---------- */
.ota-main{grid-template-columns:1fr;max-width:860px}
.ota-card{padding:22px}
.ota-grid{display:grid;grid-template-columns:1fr 1fr;gap:14px}
@media(max-width:720px){.ota-grid{grid-template-columns:1fr}}
.ota-panel{background:var(--glass);border:1px solid var(--line2);border-radius:18px;padding:15px;min-width:0}
.drop{position:relative;border:1.5px dashed rgba(56,232,255,.35);border-radius:18px;padding:24px 16px;text-align:center;cursor:pointer;transition:all var(--tr);background:rgba(56,232,255,.04);display:flex;flex-direction:column;align-items:center;gap:5px}
.drop:hover,.drop.over{border-color:var(--acc);background:rgba(56,232,255,.09);box-shadow:inset 0 0 40px rgba(56,232,255,.08)}
.drop input{position:absolute;inset:0;opacity:0;cursor:pointer;width:100%;height:100%}
.drop .dropico{width:44px;height:44px;border-radius:14px;display:grid;place-items:center;background:rgba(56,232,255,.12);color:var(--acc);margin-bottom:2px}
.drop .dropico svg{width:22px;height:22px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.drop b{font-size:13.5px;word-break:break-word}
.progress{height:9px;border-radius:999px;background:var(--line2);overflow:hidden;margin-top:12px}
.progress .bar{height:100%;width:0%;border-radius:999px;background:linear-gradient(90deg,var(--acc),var(--acc2));transition:width .15s linear;box-shadow:0 0 16px var(--acc)}
.ota-actions{display:flex;flex-wrap:wrap;gap:2px;margin-top:12px}
.spinner{width:16px;height:16px;border:2px solid rgba(255,255,255,.3);border-top-color:var(--acc);border-radius:50%;display:inline-block;animation:spin .8s linear infinite;vertical-align:-3px}
)CSS";

// ============================== HTML: dashboard ==============================
static const char DASH_HTML[] = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#05080f" id="metaTheme"><link rel="icon" href="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><rect width='32' height='32' rx='9' fill='%2338e8ff'/><path d='M7 16h5l2-6 4 12 2-6h5' stroke='%23041820' stroke-width='2.4' fill='none' stroke-linecap='round' stroke-linejoin='round'/></svg>">
<title>{{DEV}} · Hava Monitörü</title><style>{{CSS}}</style></head><body>
<header class="topbar">
<div class="brand"><span class="logo" id="logoDot"><svg viewBox="0 0 24 24"><path d="M3 12h4l2-6 4 12 2-6h6"/></svg></span>
<div class="brandtxt"><h1 id="devName">{{DEV}}</h1><small>Hava Kalitesi Monitörü</small></div></div>
<span id="pill" class="pill OK">...</span><span class="chip ok" id="diChip">DI --</span><span class="livedot"><i></i>canlı</span>
<nav class="toplinks" id="topNav"><a href="#hero">Panel</a><a href="#graphs">Grafikler</a><a href="#lcd">Ekran</a><a href="#settings">Ayarlar</a></nav>
<div class="topact"><span class="hmeta" id="hmeta">bağlanıyor...</span>
<button class="btn ghost sm" id="buzzTop" onclick="toggleBuzz()">Sessiz</button>
<button class="btn ghost sm" id="themeBtn" onclick="toggleTheme()" aria-label="Tema değiştir">Tema</button></div>
</header>
<div id="updBanner" class="hidden" style="max-width:1280px;margin:14px auto 0;padding:0 18px"><div class="banner err" id="updBannerTxt"></div></div>
<div id="toasts"></div>
<main id="dashMain">
<section class="hero st-ok" id="hero">
<div class="hero-main">
<div class="di-label">Tehlike Endeksi</div>
<div class="di-wrap"><div class="di-ring"><svg viewBox="0 0 120 120"><circle class="trk" cx="60" cy="60" r="52"></circle><circle class="val" id="diArc" cx="60" cy="60" r="52" stroke-dasharray="326.7" stroke-dashoffset="326.7"></circle></svg><div class="di-center"><div class="di-big" id="diHero">--</div><div class="di-word" id="diWord">ölçülüyor...</div></div></div>
<div class="di-side"><div class="statusline"><span class="sdot"></span><b id="heroStatus">Hava temiz</b></div>
<p class="mut di-sub" id="diSub">Hava, sıcaklık, nem ve ışık birlikte değerlendirilir.</p>
<div class="tiles">
<div class="tile"><span class="ico"><svg viewBox="0 0 24 24"><path d="M3 8h11a3 3 0 1 0-3-3"/><path d="M3 12h16a3 3 0 1 1-3 3"/><path d="M3 16h8"/></svg></span><div><div class="tv" id="tileAir">--</div><div class="tl">Hava</div></div></div>
<div class="tile"><span class="ico"><svg viewBox="0 0 24 24"><path d="M10 13V5a2 2 0 1 1 4 0v8a4 4 0 1 1-4 0Z"/><path d="M12 17v-6"/></svg></span><div><div class="tv" id="tileTemp">--</div><div class="tl">Sıcaklık</div></div></div>
<div class="tile"><span class="ico"><svg viewBox="0 0 24 24"><path d="M12 3c3.5 4.2 6 7.4 6 10.5a6 6 0 0 1-12 0C6 10.4 8.5 7.2 12 3Z"/></svg></span><div><div class="tv" id="tileHum">--</div><div class="tl">Nem</div></div></div>
<div class="tile"><span class="ico"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M19.1 4.9l-1.4 1.4M6.3 17.7l-1.4 1.4"/></svg></span><div><div class="tv" id="tileLight">--</div><div class="tl">Ortam ışığı</div></div></div>
</div></div></div>
</div>
<div class="hero-chart"><div class="cardhead"><div><div class="eyebrow">Canlı eğilim</div><div class="cardtitle">Son ölçümler</div></div><div class="tabs" id="heroTabs"></div></div>
<div class="chart-wrap"><canvas id="heroChart" width="600" height="236"></canvas><div class="tip hidden" id="heroTip"></div></div>
<div class="legend" id="heroLegend"></div><div class="mut" id="heroLeg">--</div></div>
</section>
<section class="card" id="graphs" style="grid-column:1/-1"><div class="cardhead"><div><div class="eyebrow">Analiz</div><h2>Grafikler</h2></div><div class="mut" id="chartLeg">--</div></div>
<div class="tabs" id="metricTabs"></div><div class="tabs ranges" id="rangeTabs"></div>
<div class="chart-wrap"><canvas id="mainChart" width="600" height="270"></canvas><div class="tip hidden" id="mainTip"></div></div>
<div class="legend" id="mainLegend"></div></section>
<section class="card" id="sys"><div class="cardhead"><div><div class="eyebrow">Sistem</div><h2>Durum</h2></div></div><div id="faultBox"></div>
<div class="row"><span>Genel durum</span><span id="sysState">--</span></div>
<div class="row"><span>WiFi</span><span id="ssid">--</span></div>
<div class="row"><span>Sinyal</span><span id="rssi">--</span></div>
<div class="row"><span>Adres</span><span id="ip">--</span></div>
<div class="row"><span>Açık kalma</span><span id="up">--</span></div>
<div class="row"><span>Sürüm</span><span id="fwv">{{FW}}</span></div>
<details><summary>Teknik detaylar</summary>
<div class="row"><span>Ham hava değeri</span><span id="ao">--</span></div>
<div class="row"><span>Gaz eşiği (dijital)</span><span id="d0">--</span></div>
<div class="row"><span>Öğrenilen temiz hava</span><span id="base">--</span></div>
<div class="row"><span>Uyarı / alarm seviyesi</span><span id="thr">--</span></div>
<div class="row"><span>Ham IR / ışık</span><span id="irV">--</span></div>
<div class="row"><span>IR uyarı / alarm</span><span id="irThr">--</span></div>
<div class="row"><span>Işık uyarı / alarm</span><span id="ldrThr">--</span></div>
<div class="row"><span>Kızılötesi kırpışma</span><span id="flick">--</span></div>
<div class="row"><span>Hava değişim hızı</span><span id="trend">--</span></div>
<div class="row"><span>Işık kandırması</span><span id="fool">--</span></div>
<div class="row"><span>Sıcaklık sensörü</span><span id="dht">--</span></div>
<div class="row"><span>Cihaz adresi (mDNS)</span><span id="mdns">--</span></div>
<div class="row"><span>Boş bellek</span><span id="heap">--</span></div>
<div class="row"><span>Tehlike skoru</span><span id="diRow">--</span></div>
<div class="row"><span>Baz / eşikler</span><span id="infoThr">--</span></div>
<div class="mut" id="gasSub">--</div><div class="mut" id="infoBase">--</div>
</details></section>
<section class="card" id="card-climate"><div class="cardhead"><div><div class="eyebrow">Konfor</div><h2>Sıcaklık &amp; Nem</h2></div></div>
<div class="big" id="tempBig">--</div><div class="mut" id="comfort">--</div>
<div class="statrow"><div class="stat"><span class="sl">Nem</span><b id="hum">--</b></div><div class="stat"><span class="sl">Hava</span><b id="gasBig" class="hidden">--</b><b id="climateAir">--</b></div></div>
<div class="mut" style="margin-top:10px">Kısa aralıklarla ölçülür, değişim grafikte izlenir.</div></section>
<section class="card" id="lcd" style="grid-column:1/-1"><div class="cardhead"><div><div class="eyebrow">20x4 LCD</div><h2>Ekran Düzenleyici</h2></div><div class="mut">Anlık önizleme</div></div>
<div class="mut">Şablon seç ya da satırları {kod} ile kendin yaz. Önizleme anlık değerlerle dolar.</div>
<div class="tabs" id="lcdModeTabs"><button class="tab" data-m="0">Klasik</button><button class="tab" data-m="1">Kompakt</button><button class="tab" data-m="2">Özel</button></div>
<div id="tokRow"></div>
<div class="formgrid"><div><label>Satır 1</label><input id="lcd0" maxlength="60" value="{{LCD0}}"><label>Satır 2</label><input id="lcd1" maxlength="60" value="{{LCD1}}"></div>
<div><label>Satır 3</label><input id="lcd2" maxlength="60" value="{{LCD2}}"><label>Satır 4</label><input id="lcd3" maxlength="60" value="{{LCD3}}"></div></div>
<label>Önizleme</label><div class="lcdprev" id="lcdPrev">yükleniyor...</div>
<div style="margin-top:8px"><button class="btn" onclick="saveLcd()">LCD'yi Kaydet</button><button class="btn ghost" onclick="loadLcd()">Yenile</button><span class="hint" id="lcdHint"></span></div></section>
<section class="card" id="card-view"><div class="cardhead"><div><div class="eyebrow">Kişiselleştir</div><h2>Görünüm &amp; Menü</h2></div></div>
<div class="mut">Tema ve vurgu rengi bu tarayıcıda saklanır, cihazı etkilemez. Menü düzeni de buradan değişir.</div>
<label>Tema</label><div class="seg" id="themeSeg"><button data-t="auto">Otomatik</button><button data-t="dark">Koyu</button><button data-t="light">Açık</button></div>
<label>Vurgu rengi</label><div class="accrow" id="accRow"></div>
<label>Ana menü düzeni (sırala / gizle)</label><div id="layList"></div>
<div style="margin-top:8px"><button class="btn ghost sm" onclick="resetLayout()">Düzeni sıfırla</button></div></section>
<section class="card" id="card-integr"><div class="cardhead"><div><div class="eyebrow">Yakında</div><h2>Entegrasyonlar</h2></div><span class="badge warn">WIP</span></div>
<div class="banner warnb">Home Assistant / MQTT / Zigbee henüz bağlanmıyor. Bilgiler saklanır, etkisizdir.</div>
<div class="row"><span>MQTT broker</span><span id="mqState">kapalı (WIP)</span></div>
<div class="row"><span>HA discovery</span><span>yakında</span></div>
<div class="row"><span>Zigbee</span><span>ESP32-C6/H2 gerekir</span></div></section>
<section class="card" id="card-fw"><div class="cardhead"><div><div class="eyebrow">CiftPulsar OTA</div><h2>Firmware</h2></div><span class="badge" id="fwBadge">denetleniyor</span></div>
<div class="fwhero"><div><span class="mut">Yüklü sürüm</span><div class="fwver">v{{FW}}</div></div></div>
<div class="row"><span>En güncel</span><span id="fwLatest">--</span></div>
<div class="row"><span>Durum</span><span id="fwState">--</span></div>
<div class="row"><span>Son denetim</span><span id="fwChecked">--</span></div>
<div class="row"><span>Kaynak</span><span class="mono small" id="fwUrl">{{UPDV}}</span></div>
<div class="row"><span>BLE adı</span><span class="mono">{{BLE}}</span></div>
<div class="fw-actions"><button class="btn" onclick="checkUpd()">Şimdi denetle</button><a class="btn ghost" href="/update">.bin yükle</a><a class="btn ghost" href="https://bcan77.github.io/ciftpulsar-ota/" target="_blank" rel="noopener">OTA portalı</a></div>
<div class="hint">WiFi: tarayıcıdan /update. BLE: Chrome'da OTA portalı → BLE sekmesi. Otomatik denetim 6 saatte bir yapılır.</div></section>
<section class="card" id="card-ctrl"><div class="cardhead"><div><div class="eyebrow">Hızlı işlem</div><h2>Kontroller</h2></div></div>
<div class="ctrlgrid"><button class="btn" id="buzzBtn" onclick="toggleBuzz()">Buzzer: ...</button>
<button class="btn ghost" onclick="doCal()">Havayı yeniden öğren</button>
<button class="btn ghost" onclick="if(confirm('Cihaz yeniden başlasın mı? Ekranda göreceksiniz.'))fetch('/reboot',{method:'POST'})">Yeniden başlat</button>
<a class="btn ghost" href="/setup">Kurulum sihirbazı</a>
<a class="btn ghost" href="/bulut">Bulut bağlantısı</a></div>
<div class="hint" id="buzzHint"></div></section>
<section class="card" id="settings" style="grid-column:1/-1"><div class="cardhead"><div><div class="eyebrow">Yapılandırma</div><h2>Ayarlar</h2></div><div class="mut">Kaydetmek yeniden başlatır</div></div>
<form method="POST" action="/save">
<div class="formgrid">
<div class="fieldset"><h3>Cihaz</h3>
<label>Cihaz adı</label><input name="name" value="{{NAMEV}}" maxlength="24">
<label>Isınma süresi (sn)</label><input name="warmup" type="number" min="0" max="120" value="{{WARMUPV}}">
<label>Ekran tipi</label><select name="ui"><option value="0" {{UI0S}}>Klasik menü</option><option value="1" {{UI1S}}>Kompakt bilgi</option><option value="2" {{UI2S}}>Özel (düzenleyici)</option></select>
<label class="switch"><input type="checkbox" name="buzzer" value="1" {{BUZZC}}><span class="track"></span><span>Sesli uyarı açık</span></label></div>
<div class="fieldset"><h3>Ağ</h3>
<label>WiFi ağı (önce tara, listeden seç)</label><div class="inline"><select id="scanSel" style="flex:1"><option value="">-- önce Tara --</option></select><button type="button" class="btn ghost sm" onclick="doScan()">Tara</button></div>
<label>WiFi adı (elle, boş = kendi ağında çalış)</label><input name="ssid" id="ssidIn" value="{{SSIDV}}" maxlength="32">
<label>WiFi şifresi</label><input name="pass" type="password" value="" placeholder="(boş = kayıtlı kalsın)" maxlength="64">
<div class="hint">Kaydedince cihaz yeniden başlar; LCD'de yeni adres görünür.</div></div>
<div class="fieldset"><h3>Hassasiyet</h3>
<div class="grid2"><div><label>Hava uyarı</label><input name="warn" type="number" min="50" max="2000" value="{{WARNV}}"></div><div><label>Hava alarm</label><input name="alarm" type="number" min="100" max="3000" value="{{ALARMV}}"></div>
<div><label>IR uyarı</label><input name="irwarn" type="number" min="100" max="2000" value="{{IRWARNV}}"></div><div><label>IR alarm</label><input name="iralarm" type="number" min="200" max="3000" value="{{IRALARMV}}"></div>
<div><label>Işık uyarı</label><input name="ldrwarn" type="number" min="100" max="2000" value="{{LDRWARNV}}"></div><div><label>Işık alarm</label><input name="ldralarm" type="number" min="200" max="3000" value="{{LDRALARMV}}"></div></div>
<div class="hint">Küçük değer = daha hassas. Temiz hava bazının üstüne eklenir.</div></div>
<div class="fieldset"><h3>CiftPulsar OTA</h3>
<label>Sürüm adresi</label><div class="inline"><input name="updateurl" id="updIn" value="{{UPDV}}" placeholder="https://mth.tc/havaguncel" maxlength="128"><button type="button" class="btn ghost sm" onclick="document.getElementById('updIn').value='https://mth.tc/havaguncel'">Varsayılan</button></div>
<div class="hint">Varsayılan: <b>https://mth.tc/havaguncel</b> · Kapatmak için <b>off</b> yazın.</div>
<div class="row"><span>Cihaz OTA adı</span><span class="mono">{{BLE}}</span></div>
<div class="row"><span>Portal</span><span class="mono small">bcan77.github.io/ciftpulsar-ota</span></div></div>
<div class="fieldset"><h3>Entegrasyon (WIP)</h3>
<label>MQTT broker</label><div class="inline"><input name="mqhost" value="{{MQHOST}}" placeholder="192.168.1.10" maxlength="64"><input name="mqport" type="number" min="1" max="65535" value="{{MQPORT}}" style="max-width:110px"></div>
<label>MQTT kullanıcı</label><input name="mquser" value="{{MQUSER}}" maxlength="32">
<label class="switch"><input type="checkbox" name="hadisc" value="1" {{HADISC}}><span class="track"></span><span>Home Assistant discovery</span></label>
<div class="hint">Henüz bağlanmıyor; bilgiler saklanır.</div></div>
</div>
<div class="formactions"><button class="btn" type="submit">Kaydet &amp; Yeniden Başlat</button>
<button class="btn danger" type="button" onclick="if(confirm('WiFi ve ayarlar silinip kurulum moduna dönülsün mü?')){fetch('/reset',{method:'POST'})}">Fabrika ayarları</button>
<span class="hint">Kaydetme cihazı yeniden başlatır. Açılışta hava yeniden öğrenilir.</span></div></form></section>
</main><footer><span id="devFoot">{{DEV}}</span> · ortam izleyici · <span id="footIp"></span> · <span id="mode">--</span> · <span class="mono">v{{FW}}</span></footer>
<script>
/* ---- helpers ---- */
function $(id){return document.getElementById(id);}
function setText(id,v){var e=$(id);if(e)e.textContent=v;}
function toast(m,ok){var w=$('toasts');if(!w)return;var d=document.createElement('div');d.className='toast'+(ok==='ok'?' ok':(ok==='err'?' err':''));d.textContent=m;w.appendChild(d);setTimeout(function(){d.style.opacity='0';setTimeout(function(){d.remove();},300);},2800);}
/* ---- tema ---- */
var ACCENTS=['#38e8ff','#34d399','#8b5cf6','#fbbf24','#f472b6'];
function gmTheme(){return localStorage.getItem('gm-theme')||'auto';}
function gmResolved(){var t=gmTheme();if(t==='auto')return (window.matchMedia&&matchMedia('(prefers-color-scheme: light)').matches)?'light':'dark';return t;}
function applyTheme(){var r=gmResolved();document.documentElement.setAttribute('data-theme',r);
var mt=$('metaTheme');if(mt)mt.setAttribute('content',r==='light'?'#eef4ff':'#05080f');
var b=$('themeBtn');if(b)b.textContent=(r==='light'?'Koyu':'Açık');
var s=$('themeSeg');if(s)s.querySelectorAll('button').forEach(function(x){x.classList.toggle('on',x.dataset.t===gmTheme());});
try{if(window._histTimer)hist();}catch(e){}}
function initTheme(){applyTheme();var a=localStorage.getItem('gm-acc');if(a)document.documentElement.style.setProperty('--acc',a);
try{if(window.matchMedia)matchMedia('(prefers-color-scheme: light)').addEventListener('change',function(){if(gmTheme()==='auto')applyTheme();});}catch(e){}
renderAcc();}
function toggleTheme(){var r=gmResolved();localStorage.setItem('gm-theme',r==='light'?'dark':'light');applyTheme();}
function setTheme(t){localStorage.setItem('gm-theme',t);applyTheme();toast(t==='auto'?'Otomatik tema':(t==='light'?'Açık tema':'Koyu tema'));}
function renderAcc(){var w=$('accRow');if(!w)return;w.innerHTML='';var cur=localStorage.getItem('gm-acc')||ACCENTS[0];
ACCENTS.forEach(function(c){var d=document.createElement('button');d.className='acc-dot'+(c===cur?' on':'');d.style.background=c;d.title=c;d.setAttribute('aria-label','vurgu '+c);
d.onclick=function(){localStorage.setItem('gm-acc',c);document.documentElement.style.setProperty('--acc',c);renderAcc();try{hist();}catch(e){}};w.appendChild(d);});}
initTheme();
/* ---- düzenlenebilir ana menü ---- */
var SECTIONS=[{id:'hero',label:'Özet'},{id:'graphs',label:'Grafikler'},{id:'sys',label:'Durum'},{id:'card-climate',label:'İklim'},{id:'lcd',label:'Ekran'},{id:'card-view',label:'Görünüm'},{id:'card-integr',label:'Entegrasyon'},{id:'card-fw',label:'Firmware'},{id:'card-ctrl',label:'Kontroller'},{id:'settings',label:'Ayarlar'}];
function getLayout(){try{var l=JSON.parse(localStorage.getItem('gm-layout-v1')||'null');if(Array.isArray(l)&&l.length){
var ids={};SECTIONS.forEach(function(s){ids[s.id]=1;});l=l.filter(function(x){return x&&ids[x.id];});
SECTIONS.forEach(function(s){if(!l.find(function(x){return x.id===s.id;}))l.push({id:s.id,show:true});});return l;}}catch(e){}
return SECTIONS.map(function(s){return {id:s.id,show:true};});}
function applyLayout(){var lay=getLayout();var main=$('dashMain');if(!main)return;
lay.forEach(function(x){var el=$(x.id);if(el){el.classList.toggle('hidden',x.show===false);main.appendChild(el);}});
var nav=$('topNav');if(nav){nav.innerHTML='';lay.forEach(function(x){if(x.show===false)return;
var s=SECTIONS.find(function(z){return z.id===x.id;});if(!s)return;var a=document.createElement('a');a.href='#'+x.id;a.textContent=s.label;nav.appendChild(a);});}
renderLayEditor();}
function renderLayEditor(){var w=$('layList');if(!w)return;var lay=getLayout();w.innerHTML='';
lay.forEach(function(x,i){var s=SECTIONS.find(function(z){return z.id===x.id;});if(!s)return;
var r=document.createElement('div');r.className='lay-row'+(x.show===false?' off':'');
var c=document.createElement('input');c.type='checkbox';c.checked=x.show!==false;c.title='göster/gizle';
c.onchange=function(){lay[i].show=c.checked;localStorage.setItem('gm-layout-v1',JSON.stringify(lay));applyLayout();};
var n=document.createElement('span');n.className='nm';n.textContent=s.label;
var up=document.createElement('button');up.className='mv';up.textContent='↑';up.title='yukarı';
up.onclick=function(){if(i>0){var t=lay[i-1];lay[i-1]=lay[i];lay[i]=t;localStorage.setItem('gm-layout-v1',JSON.stringify(lay));applyLayout();}};
var dn=document.createElement('button');dn.className='mv';dn.textContent='↓';dn.title='aşağı';
dn.onclick=function(){if(i<lay.length-1){var t=lay[i+1];lay[i+1]=lay[i];lay[i]=t;localStorage.setItem('gm-layout-v1',JSON.stringify(lay));applyLayout();}};
r.appendChild(c);r.appendChild(n);r.appendChild(up);r.appendChild(dn);w.appendChild(r);});}
function resetLayout(){localStorage.removeItem('gm-layout-v1');applyLayout();toast('Menü düzeni sıfırlandı','ok');}
applyLayout();
var ts=$('themeSeg');if(ts)ts.querySelectorAll('button').forEach(function(b){b.onclick=function(){setTheme(b.dataset.t);};});
/* ---- status ---- */
let buzz=false,lastStatus=null;
const METRICS=[
 {id:'gas',label:'Hava',key:'ao',color:'#38e8ff',dec:0,minSpan:200,span:'hava kirliliği'},
 {id:'temp',label:'Sıcaklık',key:'t',color:'#f472b6',dec:1,minSpan:5,span:'°C'},
 {id:'hum',label:'Nem',key:'h',color:'#60a5fa',dec:0,minSpan:10,span:'% nem'},
 {id:'ir',label:'Kızılötesi',key:'ir',color:'#fb923c',dec:0,minSpan:200,span:'kızılötesi'},
 {id:'ldr',label:'Işık',key:'ldr',color:'#fbbf24',dec:0,minSpan:200,span:'ışık'},
 {id:'di',label:'Tehlike',key:'di',color:'#fb7185',dec:0,minSpan:20,fixed:[0,100],span:'0-100'}];
const HERO_TABS=[{id:'all',label:'Hepsi'}].concat(METRICS);
let heroMetric='all',curMetric='di',curRange='live',availRanges=['live'];
function airWord(s){return s==='ALARM'?'Gaz algılandı!':(s==='WARN'?'Hava kirleniyor':'Hava temiz');}
function lightWord(v,base,warn,alarm){if(v==null)return '--';if(v>=alarm)return 'Çok parlak';if(v>=warn)return 'Aydınlık';if(v>=base)return 'Loş';return 'Karanlık';}
function comfort(t,h){if(t==null)return '--';let c=t<18?'Serin':(t>26?'Sıcak':'Rahat');if(h!=null)c+=h<30?' • Kuru':(h>60?' • Nemli':' • Normal');return c;}
function trendWord(t){if(t==null)return 'sabit';if(t>=30)return 'hızla yükseliyor';if(t>=5)return 'yükseliyor';if(t<=-5)return 'düşüyor';return 'sabit';}
function ago(sec){sec=Math.round(sec);if(sec<90)return sec+'sn önce';var m=Math.round(sec/60);if(m<90)return m+'dk önce';var h=Math.round(m/60);if(h<48)return h+'sa önce';return Math.round(h/24)+'g önce';}
async function status(){try{const r=await fetch('/api/status',{cache:'no-store'});const j=await r.json();lastStatus=j;
const p=$('pill');p.textContent=j.durum;p.className='pill '+j.status;
setText('hmeta',j.ip+' • '+j.uptime);setText('devName',j.name);setText('devFoot',j.name);
const dc=$('diChip');dc.textContent='DI '+j.di;dc.className='chip '+(j.di>=60?'alm':(j.di>=30?'warn':'ok'));
setText('diHero',j.di);const dw=$('diWord');dw.textContent=j.di>=60?'Tehlike!':(j.di>=30?'Dikkat':'Temiz');
var col=j.di>=60?'var(--alm)':(j.di>=30?'var(--warn)':'var(--ok)');
dw.style.color=col;setText('heroStatus',airWord(j.status));
var arc=$('diArc');if(arc){var C=326.7;arc.style.strokeDashoffset=String(C*(1-Math.max(0,Math.min(100,j.di))/100));arc.style.stroke=col;arc.style.color=col;}
var hero=$('hero');if(hero)hero.className='hero '+(j.di>=60?'st-alm':(j.di>=30?'st-warn':'st-ok'));
setText('tileAir',airWord(j.status));setText('tileTemp',(j.temp==null?'--':j.temp.toFixed(1)+'°C'));
setText('tileHum',(j.hum==null?'--':'%'+j.hum.toFixed(0)));setText('tileLight',lightWord(j.ldr,j.ldrBase,j.ldrWarn,j.ldrAlarm));
setText('sysState',airWord(j.status)+' • DI '+j.di);
setText('tempBig',(j.temp==null?'--':j.temp.toFixed(1)+' °C'));setText('comfort',comfort(j.temp,j.hum));setText('hum',(j.hum==null?'--':'%'+j.hum.toFixed(0)));
setText('gasBig',airWord(j.status));setText('climateAir',airWord(j.status));setText('gasSub','Hava eğilimi: '+trendWord(j.trend));
setText('ao',j.ao+' (%'+j.pct+', '+j.volts.toFixed(2)+'V)');setText('d0',j.d0+(j.d0==='LOW'?' (eşik aşıldı)':''));
setText('base',j.baseline);setText('thr',j.warn+' / '+j.alarm);setText('diRow',j.di+' (seviye '+j.diLevel+')');
setText('trend',trendWord(j.trend)+' ('+(j.trend>=0?'+':'')+j.trend+'/dk)');
setText('fool',j.flashFool?'Evet - ışık donduruldu (el feneri?)':'hayır');setText('dht',j.dhtOk?'Çalışıyor':'Sorunlu');
setText('irV',j.ir+' (eşik '+j.irWarn+'/'+j.irAlarm+')');setText('irThr',j.irWarn+' / '+j.irAlarm);setText('ldrThr',j.ldrWarn+' / '+j.ldrAlarm);
setText('flick',j.flicker+(j.flicker>8000?' (dalgalanıyor)':' (sabit)'));
const modes={'STA':'WiFi bağlantısı','AP-FALLBACK':'Yedek erişim','AP-SETUP':'Kurulum'};
setText('mode',modes[j.mode]||j.mode);setText('ssid',j.ssid||'-');
let bars=j.rssi>= -60?4:(j.rssi>=-70?3:(j.rssi>=-80?2:1));
setText('rssi',(j.rssi===0&&j.mode!=='STA')?'-':('●'.repeat(bars)+'○'.repeat(4-bars)+' '+j.rssi+' dBm'));
setText('ip',j.ip);setText('mdns',j.mdns);setText('up',j.uptime);setText('heap',j.heap+' B');setText('footIp',j.ip);buzz=j.buzzer;
setText('buzzBtn','Sesli uyarı: '+(buzz?'AÇIK':'KAPALI'));setText('buzzTop',buzz?'Sesli: Açık':'Sessiz');
setText('buzzHint',buzz?'Tehlikede ses çalar.':'Ses kapalı.');setText('infoThr',j.warn+' / '+j.alarm);setText('infoBase','baz '+j.baseline);
let fb='';if(!j.mqOk)fb+='<div class="banner err">Bir sensörde sorun var - detaylar Teknik detaylarda.</div>';if(!j.dhtOk)fb+='<div class="banner warnb">Sıcaklık sensörü okunamıyor - bağlantıyı kontrol edin.</div>';
$('faultBox').innerHTML=fb;
const ub=$('updBanner');
if(j.upd){ub.classList.remove('hidden');$('updBannerTxt').innerHTML='<b>Yeni sürüm:</b> v'+j.latest+' · <a href="/update" style="color:inherit;text-decoration:underline">Şimdi güncelle</a>';}
else ub.classList.add('hidden');
const badge=$('fwBadge');
if(badge){badge.textContent=!j.updOn?'KAPALI':(j.upd?'YENİ SÜRÜM':(j.updOk?'GÜNCEL':'DENETLENEMEDİ'));badge.className='badge '+(!j.updOn?'':(j.upd?'alm':(j.updOk?'ok':'warn')));}
setText('fwLatest',j.latest?('v'+j.latest):'--');
setText('fwState',!j.updOn?'Otomatik denetim kapalı':(j.updMsg||(j.upd?'Yeni sürüm mevcut':'Güncel')));
setText('fwChecked',j.updChecked==null||j.updChecked<0?'henüz':ago(j.updChecked));
setText('fwUrl',j.updUrl||'https://mth.tc/havaguncel');
}catch(e){}}
/* ---- charts ---- */
function css(v,d){var s=getComputedStyle(document.documentElement).getPropertyValue(v);return s?s.trim():d;}
function fit(c){var dpr=window.devicePixelRatio||1;var w=c.clientWidth||600;var h=c.clientHeight||240;
var W=Math.round(w*dpr),H=Math.round(h*dpr);if(c.width!==W||c.height!==H){c.width=W;c.height=H;}
var x=c.getContext('2d');x.setTransform(dpr,0,0,dpr,0,0);return {x:x,W:w,H:h};}
window._cc={};
function traceSeg(x,vals,X,Y){var seg=[];function flush(){if(seg.length===1){x.moveTo(seg[0][0],seg[0][1]);}
else if(seg.length>1){x.moveTo(seg[0][0],seg[0][1]);
for(var i=1;i<seg.length-1;i++){var xc=(seg[i][0]+seg[i+1][0])/2,yc=(seg[i][1]+seg[i+1][1])/2;x.quadraticCurveTo(seg[i][0],seg[i][1],xc,yc);}
var l=seg[seg.length-1];x.lineTo(l[0],l[1]);}seg=[];}
vals.forEach(function(v,i){if(v==null)flush();else seg.push([X(i),Y(v)]);});flush();}
function draw(id,data,opt){const c=$(id);if(!c)return;const f=fit(c);const x=f.x,W=f.W,H=f.H;
const L=48,B=22,T=14;x.clearRect(0,0,W,H);x.font='600 10px system-ui,sans-serif';x.lineJoin='round';x.lineCap='round';
const v=data.filter(function(z){return z!=null;});
if(!v.length){x.strokeStyle=css('--line','#243');x.setLineDash([5,4]);x.lineWidth=1.5;x.beginPath();
for(let i=0;i<=W-L-6;i++){const px=L+i;const py=T+(H-T-B)/2+Math.sin(i/16)*((H-T-B)/4);i?x.lineTo(px,py):x.moveTo(px,py);}
x.stroke();x.setLineDash([]);x.fillStyle=css('--mut','#94a3b8');x.fillText('veri birikiyor...',L+8,H/2);return;}
let mn=Math.min.apply(null,v),mx=Math.max.apply(null,v);
if(opt.fixed){mn=opt.fixed[0];mx=opt.fixed[1];}
if(opt.min!=null)mn=Math.min(mn,opt.min);if(opt.max!=null)mx=Math.max(mx,opt.max);
let need=opt.minSpan||0;if(mx-mn<need){const mid=(mx+mn)/2;mn=mid-need/2;mx=mid+need/2;}
if(mx-mn<1e-6){mx+=1;mn-=1;}const pd=(mx-mn)*0.09;mn-=pd;mx+=pd;
function Y(val){return H-B-((val-mn)/(mx-mn))*(H-T-B);}
function X(i){return L+i/((data.length-1)||1)*(W-L-12);}
(opt.bands||[]).forEach(function(b){var y1=Y(Math.min(b.to,mx)),y2=Y(Math.max(b.from,mn));if(Math.abs(y1-y2)<1)return;
x.fillStyle=b.c;x.fillRect(L,Math.min(y1,y2),W-L-6,Math.abs(y2-y1));});
var gridC=css('--line','#243');x.strokeStyle=gridC;x.fillStyle=css('--mut','#64748b');x.lineWidth=1;x.globalAlpha=.75;x.setLineDash([3,5]);
for(let g=0;g<=4;g++){const val=mn+(mx-mn)*g/4,py=Y(val);x.beginPath();x.moveTo(L,py);x.lineTo(W-6,py);x.stroke();x.fillText(val.toFixed(opt.dec||0),3,py+3);}
x.setLineDash([]);x.globalAlpha=.4;for(let g2=1;g2<=3;g2++){var vx=L+(W-L-12)*g2/4;x.beginPath();x.moveTo(vx,T);x.lineTo(vx,H-B);x.stroke();}
x.globalAlpha=1;
var iv=opt.iv||5,n=data.length;
x.fillStyle=css('--mut','#64748b');
x.fillText((opt.range?opt.range+' • ':'')+opt.span,L,H-5);x.fillText('şimdi',W-36,H-5);
if(iv&&n>1){x.fillText('-'+ago(iv*(n-1)),L+2,T+2);}
(opt.lines||[]).forEach(function(Ln){if(Ln.v==null)return;if(Ln.v<mn||Ln.v>mx)return;
x.strokeStyle=Ln.c;x.lineWidth=1.4;x.setLineDash([6,4]);x.beginPath();x.moveTo(L,Y(Ln.v));x.lineTo(W-6,Y(Ln.v));x.stroke();x.setLineDash([]);
x.fillStyle=Ln.c;var lbl=x.measureText(Ln.t).width;x.fillRect(W-10-lbl-8,Y(Ln.v)-14,lbl+8,15);
x.fillStyle='#fff';x.fillText(Ln.t,W-10-lbl-4,Y(Ln.v)-3);});
function strokeOne(dd,color,width,glow){x.strokeStyle=color;x.lineWidth=width||2.5;x.shadowColor=color;x.shadowBlur=glow==null?9:glow;
x.beginPath();traceSeg(x,dd,X,Y);x.stroke();x.shadowBlur=0;}
function fillOne(dd,color){var g=x.createLinearGradient(0,T,0,H-B);g.addColorStop(0,color+'4d');g.addColorStop(1,color+'00');
x.fillStyle=g;var run=[],start=0;
function flush(){if(run.length>1){x.beginPath();traceSeg(x,run,function(k){return X(k+start);},Y);
x.lineTo(X(start+run.length-1),H-B);x.lineTo(X(start),H-B);x.closePath();x.fill();}run=[];}
dd.forEach(function(val,i){if(val==null){flush();}else{if(!run.length)start=i;run.push(val);}});flush();}
if(opt.multi){opt.multi.forEach(function(s){fillOne(s.data,s.color);});opt.multi.forEach(function(s){strokeOne(s.data,s.color,2.2,7);});}
else{fillOne(data,opt.color);strokeOne(data,opt.color,2.6,10);}
var lv=null,li=-1;for(var k=data.length-1;k>=0;k--){if(data[k]!=null){lv=data[k];li=k;break;}}
if(lv!=null){var px=X(li),py=Y(lv);x.fillStyle=opt.color;x.shadowColor=opt.color;x.shadowBlur=12;
x.beginPath();x.arc(px,py,4.5,0,7);x.fill();x.shadowBlur=0;x.fillStyle='#fff';x.beginPath();x.arc(px,py,1.8,0,7);x.fill();}
window._cc[id]={data:data,X:X,Y:Y,L:L,W:W,iv:iv,unit:opt.span};}
function bindTip(cid,tid){var c=$(cid),t=$(tid);if(!c||!t)return;
function mv(ev){var g=window._cc[cid];if(!g||!g.data||!g.data.length){t.classList.add('hidden');return;}
var r=c.getBoundingClientRect();var cx=(ev.touches&&ev.touches[0]?ev.touches[0].clientX:ev.clientX)-r.left;
var n=g.data.length;var best=0,bd=1e9;for(var i=0;i<n;i++){var px=g.X(i);var d=Math.abs(px-cx);if(d<bd){bd=d;best=i;}}
var val=g.data[best];if(val==null){t.classList.add('hidden');return;}
var back=(n-1-best)*g.iv;t.classList.remove('hidden');
t.innerHTML=String(Math.round(val*10)/10)+' <small>'+g.unit+' • '+(back<2?'şimdi':ago(back))+'</small>';
t.style.left=Math.max(50,Math.min(g.W-50,g.X(best)))+'px';t.style.top=g.Y(val)+'px';}
function lv(){t.classList.add('hidden');}
c.addEventListener('mousemove',mv);c.addEventListener('mouseleave',lv);
c.addEventListener('touchstart',mv,{passive:true});c.addEventListener('touchmove',mv,{passive:true});c.addEventListener('touchend',lv);}
bindTip('mainChart','mainTip');bindTip('heroChart','heroTip');
function norm(v,a,b){if(v==null)return null;let n=(v-a)/(b-a);if(n<0)n=0;if(n>1)n=1;return n*100;}
function chipLegend(el,items){var w=$(el);if(!w)return;w.innerHTML='';
items.forEach(function(it){var s=document.createElement('span');s.className='lg';s.innerHTML='<i style="background:'+it.c+'"></i>'+it.t;w.appendChild(s);});}
function renderTabs(){
const ht=$('heroTabs');ht.innerHTML='';
HERO_TABS.forEach(function(m){const b=document.createElement('button');b.className='tab'+(m.id===heroMetric?' active':'');b.textContent=m.label;b.onclick=function(){heroMetric=m.id;renderTabs();hist();};ht.appendChild(b);});
const mt=$('metricTabs');mt.innerHTML='';
METRICS.forEach(function(m){const b=document.createElement('button');b.className='tab'+(m.id===curMetric?' active':'');b.textContent=m.label;b.onclick=function(){curMetric=m.id;renderTabs();hist();};mt.appendChild(b);});
const rt=$('rangeTabs');rt.innerHTML='';
availRanges.forEach(function(r){const b=document.createElement('button');b.className='tab'+(r===curRange?' active':'');b.textContent=(r==='live'?'Canlı':r);b.onclick=function(){curRange=r;renderTabs();hist();};rt.appendChild(b);});}
async function hist(){try{const r=await fetch('/api/history?range='+curRange,{cache:'no-store'});const j=await r.json();
if(j.ranges&&j.ranges.length){availRanges=j.ranges;if(availRanges.indexOf(curRange)<0)curRange=availRanges[availRanges.length-1];renderTabs();}
const m=METRICS.find(function(z){return z.id===curMetric;});
let lines=[];let bands=[];
if(m.id==='gas'){lines=[{v:j.warn,c:'#fbbf24',t:'uyarı'},{v:j.alarm,c:'#fb7185',t:'alarm'}];bands=[{from:j.warn,to:j.alarm,c:'rgba(251,191,36,.06)'},{from:j.alarm,to:99999,c:'rgba(251,113,133,.07)'}];}
if(m.id==='di'){lines=[{v:30,c:'#fbbf24',t:'dikkat 30'},{v:60,c:'#fb7185',t:'tehlike 60'}];bands=[{from:30,to:60,c:'rgba(251,191,36,.06)'},{from:60,to:100,c:'rgba(251,113,133,.08)'}];}
draw('mainChart',j[m.key]||[],{color:m.color,dec:m.dec,minSpan:m.minSpan,fixed:m.fixed,span:m.span,range:j.range,iv:j.interval||5,lines:lines,bands:bands});
chipLegend('mainLegend',[{c:m.color,t:m.label},{c:'#fbbf24',t:'uyarı '+j.warn},{c:'#fb7185',t:'alarm '+j.alarm}].filter(function(x,i){return m.id==='gas'||m.id==='di'||i===0;}));
setText('chartLeg',m.label+' • '+j.range+' • '+j.count+' nokta'+(m.id==='gas'?(' • uyarı '+j.warn+' / alarm '+j.alarm):''));
if(heroMetric==='all'){
const gas=(j.ao||[]).map(function(v){return norm(v,j.baseline,j.alarm);});
const tp=(j.t||[]).map(function(v){return v==null?null:Math.max(0,Math.min(100,v/40*100));});
draw('heroChart',[],{color:'#38e8ff',dec:0,minSpan:20,fixed:[0,100],span:'normalize 0-100',range:j.range,iv:j.interval||5,multi:[
{data:j.di||[],color:'#fb7185'},{data:gas,color:'#38e8ff'},{data:tp,color:'#f472b6'},{data:j.h||[],color:'#60a5fa'}]});
chipLegend('heroLegend',[{c:'#fb7185',t:'tehlike'},{c:'#38e8ff',t:'hava'},{c:'#f472b6',t:'sıcaklık'},{c:'#60a5fa',t:'nem'}]);
setText('heroLeg','Hepsi (0-100 normalize) • '+j.range+' • '+j.count+' nokta');
}else{
const hm=HERO_TABS.find(function(z){return z.id===heroMetric;});
let hl=[];if(hm.id==='gas')hl=[{v:j.warn,c:'#fbbf24',t:'uyarı'},{v:j.alarm,c:'#fb7185',t:'alarm'}];
if(hm.id==='di')hl=[{v:30,c:'#fbbf24',t:'dikkat'},{v:60,c:'#fb7185',t:'tehlike'}];
draw('heroChart',j[hm.key]||[],{color:hm.color||'#fb7185',dec:hm.dec||0,minSpan:hm.minSpan||20,fixed:hm.fixed,span:hm.span||'',range:j.range,iv:j.interval||5,lines:hl});
chipLegend('heroLegend',[{c:hm.color||'#fb7185',t:hm.label}]);
setText('heroLeg',hm.label+' • '+j.range+' • canlı 0.5sn örnekleme');
}
}catch(e){}}
/* ---- LCD editor ---- */
const TOKENS=['{TEMP}','{HUM}','{AO}','{VOLT}','{PCT}','{IR}','{LDR}','{DI}','{STATUS}','{IP}','{UP}','{NAME}','{SSID}','{FW}','{BAR}'];
let lcdFocus='lcd0';
function renderTokens(){const d=$('tokRow');d.innerHTML='';
TOKENS.forEach(function(t){const b=document.createElement('button');b.type='button';b.className='btn ghost sm tokbtn';b.textContent=t;b.onclick=function(){insTok(t);};d.appendChild(b);});
const s=document.createElement('button');s.type='button';s.className='btn sm tokbtn';s.textContent='Tehlike snippeti ekle';s.onclick=function(){insTok('DI:{DI} {STATUS}');};d.appendChild(s);
['lcd0','lcd1','lcd2','lcd3'].forEach(function(id){$(id).addEventListener('focus',function(){lcdFocus=id;});});}
function insTok(t){const el=$(lcdFocus)||$('lcd0');const s=el.selectionStart||el.value.length;el.value=(el.value.slice(0,s)+t+el.value.slice(el.selectionEnd||s)).slice(0,60);el.focus();}
async function loadLcd(){try{const r=await fetch('/api/lcd',{cache:'no-store'});const j=await r.json();
$('lcdPrev').textContent=(j.preview||[]).join('\n');
document.querySelectorAll('#lcdModeTabs .tab').forEach(function(b){b.classList.toggle('active',+b.dataset.m===j.mode);});
}catch(e){}}
async function saveLcd(){try{const act=document.querySelector('#lcdModeTabs .tab.active');const body='mode='+((act&&act.dataset.m)||2)+'&lcd0='+encodeURIComponent($('lcd0').value)+'&lcd1='+encodeURIComponent($('lcd1').value)+'&lcd2='+encodeURIComponent($('lcd2').value)+'&lcd3='+encodeURIComponent($('lcd3').value);
await fetch('/api/lcd',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body});
$('lcdHint').textContent='Kaydedildi.';toast('LCD kaydedildi','ok');loadLcd();}catch(e){toast('LCD kaydedilemedi','err');}}
document.querySelectorAll('#lcdModeTabs .tab').forEach(function(b){b.onclick=function(){document.querySelectorAll('#lcdModeTabs .tab').forEach(function(z){z.classList.remove('active');});b.classList.add('active');};});
/* ---- actions ---- */
async function doScan(){const s=$('scanSel');s.innerHTML='<option>taranıyor...</option>';
try{const r=await fetch('/api/scan');const j=await r.json();s.innerHTML='';
if(!j.length){s.innerHTML='<option value="">(bulunamadı - elle yazın)</option>';toast('Ağ bulunamadı','err');}
else toast(j.length+' ağ bulundu','ok');
j.forEach(function(n){const o=document.createElement('option');o.value=n.ssid;o.textContent=n.ssid+' ('+n.rssi+'dBm)';s.appendChild(o)});
s.onchange=function(){$('ssidIn').value=s.value}}catch(e){s.innerHTML='<option>tarama başarısız</option>';toast('Tarama başarısız','err');}}
async function toggleBuzz(){try{await fetch('/api/buzzer',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'on='+(buzz?'0':'1')});status();toast(buzz?'Sesli uyarı kapatıldı':'Sesli uyarı açıldı','ok');}catch(e){toast('Buzzer değişmedi','err');}}
async function doCal(){if(!confirm('Bulunduğunuz hava temiz hava olarak öğretilsin mi?'))return;await fetch('/api/calibrate',{method:'POST'});toast('Yeniden öğrenme başladı','ok');status();}
async function checkUpd(){toast('Sürüm denetleniyor...');try{const r=await fetch('/api/check-update',{method:'POST'});const j=await r.json();toast(j.upd?('Yeni sürüm: v'+j.latest):(j.msg||'Güncel'),j.upd?'ok':(j.ok?'':'err'));}catch(e){toast('Denetim başarısız','err');}status();}
renderTokens();renderTabs();status();hist();loadLcd();
setInterval(status,2000);setInterval(loadLcd,5000);
let tick=0;window._histTimer=setInterval(function(){tick++;const live=(curRange==='live');if(live||tick%10===0)hist();},1000);
window.addEventListener('resize',function(){hist();});
</script></body></html>)HTML";

// ============================== HTML: setup wizard ==============================
static const char SETUP_HTML[] = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#05080f" id="metaTheme"><title>{{DEV}} · Kurulum</title><style>{{CSS}}</style></head><body>
<header class="topbar"><div class="brand"><span class="logo"><svg viewBox="0 0 24 24"><path d="M3 12h4l2-6 4 12 2-6h6"/></svg></span>
<div class="brandtxt"><h1>{{DEV}} · Kurulum</h1><small>İlk kurulum sihirbazı</small></div></div>
<span class="hmeta">http://192.168.4.1 · adım <b id="stepNo">1</b>/6</span>
<div class="topact"><button class="btn ghost sm" onclick="toggleTheme()">Tema</button></div></header>
<main class="wizwrap">
<section class="card wizcard">
<div class="wiz-head"><div><div class="eyebrow">CiftPulsar destekli</div><div class="cardtitle">Cihazını hazırlayalım</div></div><span class="badge ok">WiFi + BLE OTA</span></div>
<div class="wiz-progress"><i id="wizBar"></i></div>
<div class="steps-bar"><div class="dot active" id="d1">1</div><div class="sline"></div><div class="dot" id="d2">2</div><div class="sline"></div><div class="dot" id="d3">3</div><div class="sline"></div><div class="dot" id="d4">4</div><div class="sline"></div><div class="dot" id="d5">5</div><div class="sline"></div><div class="dot" id="d6">6</div></div>
<form method="POST" action="/save" id="wiz">
<fieldset class="step" id="s1" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 1/6 · WiFi</div><h2>Cihaz hangi ağa bağlansın?</h2>
<p class="steps">Ağ seçip Devam'a basın - cihaz yeniden başlamaz, kuruluma devam edersiniz. Bağlantıyı dene düğmesi şifreyi yeniden başlatmadan test eder.</p>
<label>Bulunan ağlar</label><div class="inline"><select id="scanSel" style="flex:1"><option value="">-- Tara'ya basın --</option></select><button type="button" class="btn ghost sm" onclick="doScan()">Tara</button></div>
<label>WiFi adı</label><input name="ssid" id="ssidIn" value="{{SSIDV}}" maxlength="32" placeholder="örn. EvWiFi">
<label>WiFi şifresi</label><input name="pass" id="passIn" type="password" maxlength="64" placeholder="wifi şifresi">
<div style="margin-top:8px"><button type="button" class="btn ghost" id="testBtn" onclick="testWifi()">Bağlantıyı dene (yeniden başlatmaz)</button></div>
<div id="testRes" style="margin-top:8px"></div>
<button type="button" class="btn" onclick="next()">Kaydet &amp; Devam →</button></fieldset>
<fieldset class="step hidden" id="s2" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 2/6 · Sensörler</div><h2>Ortamı tanıyalım</h2>
<p class="steps">Cihaz şu an canlı ölçüyor. Temiz havada bekleyin; bu değerler açılışta baz alınır.</p>
<div class="livegrid"><div class="stat"><span class="sl">Hava</span><b id="lsAir">--</b></div><div class="stat"><span class="sl">Kızılötesi</span><b id="lsIr">--</b></div><div class="stat"><span class="sl">Işık</span><b id="lsLdr">--</b></div><div class="stat"><span class="sl">Sıcaklık</span><b id="lsTemp">--</b></div></div>
<div class="banner info" id="liveSens" style="margin-top:10px">yükleniyor...</div>
<p class="steps">Test: ışık sensörüne el feneri tutunca ışık fırlar ama kızılötesi sabitse cihaz bunu kandırma sayar.</p>
<button type="button" class="btn ghost" onclick="back()">← Geri</button><button type="button" class="btn" onclick="next()">Kaydet &amp; Devam →</button></fieldset>
<fieldset class="step hidden" id="s3" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 3/6 · Hassasiyet</div><h2>Ne zaman uyarsın?</h2>
<p class="steps">Seviyeler, her açılışta öğrenilen temiz değerlerin üstüne eklenir. Boş bırakırsanız cihaz otomatik doldurur.</p>
<label>Hava kirliliği uyarı / alarm</label><div class="wizgrid"><input name="warn" id="wIn" type="number" min="50" max="2000" value="{{WARNV}}" oninput="updEx()"><input name="alarm" id="aIn" type="number" min="100" max="3000" value="{{ALARMV}}" oninput="updEx()"></div>
<label>Kızılötesi uyarı / alarm</label><div class="wizgrid"><input name="irwarn" type="number" min="100" max="2000" value="{{IRWARNV}}"><input name="iralarm" type="number" min="200" max="3000" value="{{IRALARMV}}"></div>
<label>Işık uyarı / alarm</label><div class="wizgrid"><input name="ldrwarn" type="number" min="100" max="2000" value="{{LDRWARNV}}"><input name="ldralarm" type="number" min="200" max="3000" value="{{LDRALARMV}}"></div>
<div class="banner info" id="exThr"></div>
<button type="button" class="btn ghost" onclick="back()">← Geri</button><button type="button" class="btn" onclick="next()">Kaydet &amp; Devam →</button></fieldset>
<fieldset class="step hidden" id="s4" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 4/6 · Ekran</div><h2>Ekranda ne görünsün?</h2>
<label>Cihaz adı</label><input name="name" id="nameIn" value="{{NAMEV}}" maxlength="24">
<label>Ekran tipi</label>
<label><input type="radio" name="ui" value="0" {{UI0C}}> Klasik: sıcaklık / hava / nem satırları</label>
<label><input type="radio" name="ui" value="1" {{UI1C}}> Kompakt: tek satır özet</label>
<label><input type="radio" name="ui" value="2" {{UI2C}}> Özel: kendi düzenin</label>
<div class="wizgrid"><div><label>Özel satır 1</label><input name="lcd0" value="{{LCD0}}" maxlength="60"></div><div><label>Özel satır 2</label><input name="lcd1" value="{{LCD1}}" maxlength="60"></div>
<div><label>Özel satır 3</label><input name="lcd2" value="{{LCD2}}" maxlength="60"></div><div><label>Özel satır 4</label><input name="lcd3" value="{{LCD3}}" maxlength="60"></div></div>
<label>Isınma süresi sn (0-120)</label><input name="warmup" type="number" min="0" max="120" value="{{WARMUPV}}">
<div class="hint">Sensör ısınmadan doğru ölçmez. İlk açılışta 60-120 sn önerilir.</div>
<label class="switch"><input type="checkbox" name="buzzer" value="1" {{BUZZC}}><span class="track"></span><span>Sesli uyarı açık</span></label>
<button type="button" class="btn ghost" onclick="back()">← Geri</button><button type="button" class="btn" onclick="next()">Kaydet &amp; Devam →</button></fieldset>
<fieldset class="step hidden" id="s5" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 5/6 · OTA &amp; Bağlantılar</div><h2>Güncelleme ve entegrasyon</h2>
<div class="banner okb"><b>CiftPulsar OTA hazır.</b> WiFi (HTTP) veya BLE ile kablosuz güncelleme yapabilirsiniz. Portal: <b>bcan77.github.io/ciftpulsar-ota</b></div>
<div class="row"><span>Yüklü sürüm</span><span>v{{FW}}</span></div>
<div class="row"><span>BLE adı</span><span class="mono">{{BLE}}</span></div>
<label>Sürüm adresi (varsayılan: mth.tc/havaguncel)</label><input name="updateurl" value="{{UPDV}}" placeholder="https://mth.tc/havaguncel" maxlength="128">
<div class="hint">Boş = varsayılan. Kapatmak için <b>off</b> yazın.</div>
<div class="banner warnb" style="margin-top:12px">YAPIM AŞAMASINDA: MQTT / Home Assistant bilgileri kaydedilir ama bağlantı kurulmaz.</div>
<label>MQTT broker</label><input name="mqhost" value="{{MQHOST}}" placeholder="192.168.1.10" maxlength="64">
<label>MQTT port</label><input name="mqport" type="number" min="1" max="65535" value="{{MQPORT}}">
<label>MQTT kullanıcı</label><input name="mquser" value="{{MQUSER}}" maxlength="32">
<label class="switch"><input type="checkbox" name="hadisc" value="1" {{HADISC}}><span class="track"></span><span>Home Assistant discovery (yakında)</span></label>
<button type="button" class="btn ghost" onclick="back()">← Geri</button><button type="button" class="btn" onclick="next()">Kaydet &amp; Devam →</button></fieldset>
<fieldset class="step hidden" id="s6" style="border:0;padding:0;margin:0">
<div class="steplabel">Adım 6/6 · Özet</div><h2>Her şey hazır mı?</h2>
<div class="banner info" id="sum"></div>
<p class="steps">SADECE bu düğme yeniden başlatır: cihaz ısınır, havayı öğrenir ve ekranda yeni adresi gösterir.</p>
<button type="button" class="btn ghost" onclick="back()">← Geri</button><button class="btn" type="submit">Bitir &amp; Yeniden Başlat</button></fieldset>
</form></section></main>
<footer>ortam izleyici · kurulum sihirbazı · <span class="mono">v{{FW}}</span></footer>
<script>
function $(id){return document.getElementById(id);}
function setText(id,v){var e=$(id);if(e)e.textContent=v;}
function gmTheme(){return localStorage.getItem('gm-theme')||'auto';}
function gmResolved(){var t=gmTheme();if(t==='auto')return (window.matchMedia&&matchMedia('(prefers-color-scheme: light)').matches)?'light':'dark';return t;}
function initTheme(){var a=localStorage.getItem('gm-acc');if(a)document.documentElement.style.setProperty('--acc',a);document.documentElement.setAttribute('data-theme',gmResolved());var mt=$('metaTheme');if(mt)mt.setAttribute('content',gmResolved()==='light'?'#eef4ff':'#05080f');}
function toggleTheme(){var r=gmResolved();localStorage.setItem('gm-theme',r==='light'?'dark':'light');document.documentElement.setAttribute('data-theme',gmResolved());var mt=$('metaTheme');if(mt)mt.setAttribute('content',gmResolved()==='light'?'#eef4ff':'#05080f');}
initTheme();
let step=1;const N=6;
function collect(){const f=$('wiz');const fd=new FormData(f);const p=new URLSearchParams();for(const kv of fd.entries())p.append(kv[0],kv[1]);return p.toString();}
async function saveStep(){try{await fetch('/api/setup-save',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:collect()});}catch(e){}}
function show(n){step=n;setText('stepNo',n);
for(let i=1;i<=N;i++){$('s'+i).classList.toggle('hidden',i!==n);$('d'+i).className='dot'+(i<n?' done':(i===n?' active':''));}
var bar=$('wizBar');if(bar)bar.style.width=(n/N*100)+'%';
updEx();if(n===6)summary();window.scrollTo(0,0);}
function next(){if(step===3){const w=+$('wIn').value,a=+$('aIn').value;
if(!(a>w)){alert('Alarm değeri uyarıdan büyük olmalı.');return;}}saveStep();show(Math.min(N,step+1));}
function back(){saveStep();show(Math.max(1,step-1));}
function updEx(){const w=+$('wIn').value||0,a=+$('aIn').value||0;
setText('exThr','Örnek: temiz hava 800 ise → uyarı '+(800+w)+', alarm '+(800+a)+' olur. Küçük sayı = daha hassas.');}
function esc(s){return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}
function summary(){const g=function(id){return $(id).value;};
const u=document.querySelector('input[name="ui"]:checked').value;
$('sum').innerHTML='WiFi: <b>'+esc(g('ssidIn')||'(kendi ağı)')+'</b><br>Hassasiyet: +'+esc(g('wIn'))+' / +'+esc(g('aIn'))+'<br>Cihaz: <b>'+esc(g('nameIn'))+'</b> · Ekran: <b>'+(u==='2'?'Özel':(u==='1'?'Kompakt':'Klasik'))+'</b><br>OTA: <b>CiftPulsar WiFi + BLE</b>';}
async function doScan(){const s=$('scanSel');s.innerHTML='<option>taranıyor...</option>';
try{const r=await fetch('/api/scan');const j=await r.json();s.innerHTML='';
if(!j.length)s.innerHTML='<option value="">(bulunamadı - elle yazın)</option>';
j.forEach(function(n){const o=document.createElement('option');o.value=n.ssid;o.textContent=n.ssid+' ('+n.rssi+'dBm)';s.appendChild(o)});
s.onchange=function(){$('ssidIn').value=s.value}}catch(e){s.innerHTML='<option>tarama başarısız</option>'}}
async function testWifi(){const b=$('testBtn');const d=$('testRes');
b.textContent='Deneniyor... (12 sn sürebilir)';d.innerHTML='';
try{const body='ssid='+encodeURIComponent($('ssidIn').value)+'&pass='+encodeURIComponent($('passIn').value);
const r=await fetch('/api/test-wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body});
const j=await r.json();
if(j.ok)d.innerHTML='<div class="banner okb">Bağlantı BAŞARILI ('+j.rssi+' dBm). Devam edebilirsiniz - cihaz yeniden başlamadı.</div>';
else d.innerHTML='<div class="banner err">Bağlanılamadı - adı/şifreyi kontrol edin. Kuruluma yine de devam edebilirsiniz.</div>';
}catch(e){d.innerHTML='<div class="banner err">Test yapılamadı.</div>';}
b.textContent='Bağlantıyı dene (yeniden başlatmaz)';}
async function live(){try{const r=await fetch('/api/status',{cache:'no-store'});const j=await r.json();
setText('lsAir',j.ao);setText('lsIr',j.ir);setText('lsLdr',j.ldr);setText('lsTemp',j.temp==null?'--':j.temp.toFixed(1)+'°C');
setText('liveSens','Hava='+j.ao+' · Kızılötesi='+j.ir+' · Işık='+j.ldr+(j.temp==null?'':' · '+j.temp.toFixed(1)+'°C'));}catch(e){}}
updEx();setInterval(live,2000);live();
</script></body></html>)HTML";

// ============================== HTML: OTA upload page ==============================
static const char OTA_HTML[] = R"HTML(<!DOCTYPE html><html lang="tr"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#05080f" id="metaTheme"><title>{{DEV}} · OTA</title><style>{{CSS}}</style></head><body>
<header class="topbar"><div class="brand"><span class="logo"><svg viewBox="0 0 24 24"><path d="M12 3v12"/><path d="m7 8 5-5 5 5"/><path d="M5 21h14"/></svg></span>
<div class="brandtxt"><h1>{{DEV}} · OTA</h1><small>CiftPulsar Firmware Güncelleme</small></div></div>
<span class="badge ok">WiFi + BLE</span>
<div class="topact"><a class="btn ghost sm" href="/">Panele dön</a><button class="btn ghost sm" onclick="toggleTheme()">Tema</button></div></header>
<main class="ota-main">
<section class="card ota-card">
<div class="cardhead"><div><div class="eyebrow">CiftPulsar OTA</div><h2>Kablosuz Firmware Güncelleme</h2></div><span class="badge warn">Dikkatli kullanın</span></div>
<p class="mut">WiFi (HTTP) veya BLE ile güncelleyin. Güncelleme sırasında cihazı kapatmayın ve güç bağlantısını kesmeyin.</p>
<div class="ota-grid">
<div class="ota-panel"><div class="row"><span>Cihaz</span><span>{{DEV}}</span></div>
<div class="row"><span>Yüklü sürüm</span><span>v{{FW}}</span></div>
<div class="row"><span>Adres</span><span class="mono">{{IP}}</span></div>
<div class="row"><span>BLE adı</span><span class="mono">{{BLE}}</span></div>
<div class="ota-actions"><a class="btn" href="https://bcan77.github.io/ciftpulsar-ota/" target="_blank" rel="noopener">OTA Portalını Aç</a><a class="btn ghost" href="/">Panele dön</a></div>
<div class="hint" style="margin-top:10px">Portalda <b>WiFi</b> sekmesine bu IP'yi girin veya <b>BLE</b> sekmesinden cihazı seçin. BLE için Chrome/Edge gerekir.</div></div>
<div class="ota-panel"><div class="drop" id="drop"><input id="f" type="file" accept=".bin"><span class="dropico"><svg viewBox="0 0 24 24"><path d="M12 16V4"/><path d="m7 9 5-5 5 5"/><path d="M4 20h16"/></svg></span><b id="fn">.bin dosyası seçin</b><span class="mut">veya sürükleyip bırakın</span></div>
<button class="btn wide" id="upBtn" onclick="doUpdate()">Güncellemeyi Başlat</button>
<div class="progress"><div class="bar" id="bar"></div></div>
<div class="mut mono" id="status" style="margin-top:8px">Hazır.</div></div>
</div></section></main>
<footer>ortam izleyici · CiftPulsar OTA · <span class="mono">v{{FW}}</span></footer>
<script>
function $(id){return document.getElementById(id);}
function gmTheme(){return localStorage.getItem('gm-theme')||'auto';}
function gmResolved(){var t=gmTheme();if(t==='auto')return (window.matchMedia&&matchMedia('(prefers-color-scheme: light)').matches)?'light':'dark';return t;}
function applyTheme(){document.documentElement.setAttribute('data-theme',gmResolved());var mt=$('metaTheme');if(mt)mt.setAttribute('content',gmResolved()==='light'?'#eef4ff':'#05080f');}
function toggleTheme(){var r=gmResolved();localStorage.setItem('gm-theme',r==='light'?'dark':'light');applyTheme();}
applyTheme();
var file=null;
var inp=$('f'),fn=$('fn'),st=$('status'),bar=$('bar'),btn=$('upBtn');
inp.addEventListener('change',function(){file=inp.files[0];if(file)fn.textContent=file.name+' ['+Math.round(file.size/1024)+' KB]';});
['dragenter','dragover'].forEach(function(e){$('drop').addEventListener(e,function(ev){ev.preventDefault();$('drop').classList.add('over');});});
['dragleave','drop'].forEach(function(e){$('drop').addEventListener(e,function(ev){ev.preventDefault();$('drop').classList.remove('over');});});
$('drop').addEventListener('drop',function(ev){if(ev.dataTransfer.files.length){file=ev.dataTransfer.files[0];fn.textContent=file.name+' ['+Math.round(file.size/1024)+' KB]';}});
function doUpdate(){if(!file){st.textContent='Önce .bin dosyası seçin.';return;}
if(!confirm('Firmware güncellensin mi? Cihaz yeniden başlayacak.'))return;
btn.disabled=true;btn.innerHTML='<span class="spinner"></span> Yükleniyor...';st.textContent='Yükleniyor…';bar.style.width='0%';bar.style.background='';
var x=new XMLHttpRequest();x.open('POST','/update',true);
x.upload.onprogress=function(e){if(e.lengthComputable){var p=Math.round(e.loaded/e.total*100);bar.style.width=p+'%';st.textContent='Yükleniyor: %'+p+' ('+Math.round(e.loaded/1024)+'/'+Math.round(e.total/1024)+' KB)';}};
x.onload=function(){if(x.status>=200&&x.status<300){bar.style.width='100%';bar.style.background='linear-gradient(90deg,#34d399,#10b981)';st.textContent='Tamamlandı! Cihaz yeniden başlıyor…';poll();}else{st.textContent='Hata ('+x.status+'): '+x.responseText.slice(0,300);bar.style.background='linear-gradient(90deg,#fb7185,#e11d48)';btn.disabled=false;btn.textContent='Güncellemeyi Başlat';}};
x.onerror=function(){st.textContent='Ağ hatası. Kabloyu/gücü kontrol edin.';btn.disabled=false;btn.textContent='Güncellemeyi Başlat';};
var fd=new FormData();fd.append('firmware',file,file.name);x.send(fd);}
function poll(){var n=0;var iv=setInterval(function(){n++;fetch('/api/version',{cache:'no-store'}).then(function(r){if(r.ok){clearInterval(iv);st.textContent='Cihaz geri geldi! Panele yönlendiriliyor...';setTimeout(function(){location.href='/';},1200);}}).catch(function(){});if(n>40){clearInterval(iv);st.textContent='Cihaz yanıt vermiyor. LCD ekrandaki adresi kontrol edin.';}},2000);}
</script></body></html>)HTML";
