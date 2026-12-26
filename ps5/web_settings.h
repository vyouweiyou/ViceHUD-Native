#pragma once
// Built-in lightweight LAN HTTP Settings UI for ViceHUD Native v0.8.0 (port 10271)
// Zero external dependencies, single background pthread, 100% optional (offline play unaffected).

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstring>
#include <string>

#include "vice_config.h"

namespace vicehud_web {

static constexpr uint16_t kWebPort = 10271u;

static constexpr const char kSettingsHtml[] = R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>ViceHUD Native v0.10.2 设置</title>
<style>
:root{--bg:#090d16;--card:#111827;--line:#1f2937;--fg:#f3f4f6;--mut:#9ca3af;--cyan:#38bdf8;--pink:#f472b6;--red:#ef4444;--ok:#34d399}
*{box-sizing:border-box}
body{margin:0;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"PingFang SC","Microsoft YaHei",sans-serif;background:radial-gradient(circle at top right,#172554 0%,var(--bg) 52%);color:var(--fg);min-height:100vh;padding:18px}
.wrap{max-width:780px;margin:0 auto}
header{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px;margin-bottom:16px;padding-bottom:12px;border-bottom:1px solid var(--line)}
.brand{font-size:22px;font-weight:800;letter-spacing:.4px;background:linear-gradient(90deg,var(--cyan),var(--pink));-webkit-background-clip:text;-webkit-text-fill-color:transparent}
.badge{font-size:12px;color:var(--cyan);background:#0c4a6e55;border:1px solid #38bdf855;padding:3px 10px;border-radius:999px}
.tabs{display:flex;gap:8px;flex-wrap:wrap;margin-bottom:14px}
.tab{background:var(--card);border:1px solid var(--line);color:var(--mut);padding:8px 14px;border-radius:10px;cursor:pointer;font-size:14px;font-weight:600}
.tab.active{color:#fff;border-color:var(--cyan);background:#0c4a6e44}
.panel{display:none;background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px 18px;margin-bottom:14px}
.panel.active{display:block}
.row{display:flex;align-items:center;justify-content:space-between;gap:14px;padding:11px 0;border-bottom:1px solid #1f293788}
.row:last-child{border-bottom:none}
.lbl{font-size:14px;font-weight:600}
.sub{font-size:12px;color:var(--mut);margin-top:2px}
.ctl{display:flex;align-items:center;gap:10px;min-width:190px;justify-content:flex-end}
input[type=range]{width:140px;accent-color:var(--cyan)}
input[type=checkbox]{width:20px;height:20px;accent-color:var(--cyan);cursor:pointer}
select{background:#0f172a;color:#fff;border:1px solid #334155;border-radius:8px;padding:6px 10px;font-size:13px}
.val{font-family:ui-monospace,monospace;font-size:13px;color:var(--cyan);min-width:48px;text-align:right}
.bar{display:flex;gap:10px;flex-wrap:wrap;justify-content:space-between;align-items:center;margin-top:8px}
button.btn{border:none;border-radius:10px;padding:10px 16px;font-size:14px;font-weight:700;cursor:pointer}
.btn-save{background:linear-gradient(90deg,#0284c7,#db2777);color:#fff}
.btn-reset{background:#1f2937;color:#e5e7eb;border:1px solid #374151}
.btn-stop{background:#7f1d1d;color:#fecaca;border:1px solid #ef444466}
#toast{font-size:13px;color:var(--ok);min-height:20px}
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div>
      <div class="brand">ViceHUD Native</div>
      <div class="sub">PS5 GTA VI 独立离线字幕与 HUD 增强 · 实时热重载</div>
    </div>
    <span class="badge" id="ver">v0.10.2</span>
  </header>

  <div class="tabs">
    <button class="tab active" onclick="showTab('gen',this)">通用</button>
    <button class="tab" onclick="showTab('lyr',this)">滚动歌词</button>
    <button class="tab" onclick="showTab('pol',this)">警务面板</button>
    <button class="tab" onclick="showTab('aud',this)">NPC 与灵敏度</button>
  </div>

  <div id="tab-gen" class="panel active">
    <div class="row"><div><div class="lbl">总开关</div><div class="sub">关闭后隐藏所有附加 HUD 面板</div></div><div class="ctl"><input type="checkbox" id="enabled"/></div></div>
    <div class="row"><div><div class="lbl">减少动态效果（MEMC 友好）</div><div class="sub">缩短位移改为轻量渐隐，适合开启运动补偿的显示器</div></div><div class="ctl"><input type="checkbox" id="reduced_motion"/></div></div>
    <div class="row"><div><div class="lbl">游戏内手柄设置菜单呼出方式</div><div class="sub">纯离线在游戏画面内滑动触摸板或按组合键呼出原生设置面板</div></div><div class="ctl"><select id="menu_combo"><option value="0">触摸板向左滑 (默认)</option><option value="1">触摸板向右滑</option><option value="2">触摸板向上滑</option><option value="3">触摸板向下滑</option><option value="4">L1 + R1 + 十字键下</option><option value="5">关闭快捷键</option></select></div></div>
  </div>

  <div id="tab-lyr" class="panel">
    <div class="row"><div><div class="lbl">启用右侧歌词</div><div class="sub">支持车载电台、耳机电台与副驾驶听歌</div></div><div class="ctl"><input type="checkbox" id="lyrics_enabled"/></div></div>
    <div class="row"><div><div class="lbl">中英双语显示</div><div class="sub">关闭后仅显示中文歌词</div></div><div class="ctl"><input type="checkbox" id="lyrics_bilingual"/></div></div>
    <div class="row"><div><div class="lbl">连续滚动动画</div><div class="sub">开启为 280ms 缓动滚动，关闭为柔和切句</div></div><div class="ctl"><input type="checkbox" id="lyrics_scroll"/></div></div>
    <div class="row"><div><div class="lbl">歌词排数模式</div><div class="sub">三排为“上一句+当前+下一句”；双排为清爽“当前+下一句”</div></div><div class="ctl"><select id="lyrics_show_prev"><option value="true">三排（含上一句）</option><option value="false">双排（当前+下一句）</option></select></div></div>
    <div class="row"><div><div class="lbl">切歌信息横幅</div><div class="sub">切歌时渐入显示歌名、歌手与原生电台名</div></div><div class="ctl"><input type="checkbox" id="lyrics_banner"/></div></div>
    <div class="row"><div><div class="lbl">剧情对白时歌词</div><div class="sub">保持显示可避免接电话/车内剧情聊天时歌词闪烁；自动避让带 2.5s 防抖</div></div><div class="ctl"><select id="lyrics_hide_on_story"><option value="false">保持显示（默认）</option><option value="true">自动避让</option></select></div></div>
    <div class="row"><div><div class="lbl">歌词与横幅字号缩放</div><div class="sub">歌词与歌曲横幅同比联动缩放</div></div><div class="ctl"><input type="range" id="lyrics_font_scale" min="0.80" max="2.50" step="0.05"/><span class="val" id="v_lyrics_font_scale"></span></div></div>
    <div class="row"><div><div class="lbl">滚动动画时长 (ms)</div></div><div class="ctl"><input type="range" id="lyrics_anim_ms" min="0" max="600" step="20"/><span class="val" id="v_lyrics_anim_ms"></span></div></div>
    <div class="row"><div><div class="lbl">歌词区域 X 坐标</div></div><div class="ctl"><input type="range" id="lyrics_x" min="1400" max="2900" step="10"/><span class="val" id="v_lyrics_x"></span></div></div>
    <div class="row"><div><div class="lbl">歌词区域 Y 坐标</div></div><div class="ctl"><input type="range" id="lyrics_y" min="200" max="1500" step="10"/><span class="val" id="v_lyrics_y"></span></div></div>
  </div>

  <div id="tab-pol" class="panel">
    <div class="row"><div><div class="lbl">警务面板模式</div><div class="sub">战术模式含滑入/呼吸态势条；基础模式为极简贴条</div></div><div class="ctl"><select id="police_tactical"><option value="true">战术模式</option><option value="false">基础模式</option></select></div></div>
    <div class="row"><div><div class="lbl">警务卡字号与宽度缩放</div><div class="sub">字号、卡片宽度、行距同比联动防出框</div></div><div class="ctl"><input type="range" id="police_font_scale" min="0.80" max="2.50" step="0.05"/><span class="val" id="v_police_font_scale"></span></div></div>
    <div class="row"><div><div class="lbl">烟熏黑底透明度</div></div><div class="ctl"><input type="range" id="police_bg_alpha" min="0.10" max="0.85" step="0.02"/><span class="val" id="v_police_bg_alpha"></span></div></div>
    <div class="row"><div><div class="lbl">警务卡 X 坐标</div></div><div class="ctl"><input type="range" id="police_x" min="20" max="1600" step="10"/><span class="val" id="v_police_x"></span></div></div>
    <div class="row"><div><div class="lbl">警务卡 Y 坐标</div></div><div class="ctl"><input type="range" id="police_y" min="120" max="1500" step="10"/><span class="val" id="v_police_y"></span></div></div>
  </div>

  <div id="tab-aud" class="panel">
    <div class="row"><div><div class="lbl">路人 NPC 最大行数</div><div class="sub">选“关闭”可屏蔽路人字幕；推荐 1 行，嘈杂街头更清爽</div></div><div class="ctl"><select id="npc_max_lines"><option value="0">关闭（不显示路人）</option><option value="1">1 行（推荐）</option><option value="2">2 行</option></select></div></div>
    <div class="row"><div><div class="lbl">路人 NPC 拾取门槛</div><div class="sub">越高越只收近处清晰路人（默认 0.045）</div></div><div class="ctl"><input type="range" id="npc_min_gain" min="0.010" max="0.200" step="0.005"/><span class="val" id="v_npc_min_gain"></span></div></div>
    <div class="row"><div><div class="lbl">警务语音拾取门槛</div><div class="sub">默认 0.016</div></div><div class="ctl"><input type="range" id="pol_min_gain" min="0.005" max="0.150" step="0.005"/><span class="val" id="v_pol_min_gain"></span></div></div>
    <div class="row"><div><div class="lbl">语音保持迟滞 (ms)</div><div class="sub">防止声音短暂波动导致字幕闪烁</div></div><div class="ctl"><input type="range" id="hysteresis_ms" min="100" max="1500" step="50"/><span class="val" id="v_hysteresis_ms"></span></div></div>
  </div>

  <div class="bar">
    <div id="toast"></div>
    <div style="display:flex;gap:8px;flex-wrap:wrap">
      <button class="btn btn-reset" onclick="resetCfg()">还原默认</button>
      <button class="btn btn-stop" onclick="stopPlugin()">安全退出插件</button>
      <button class="btn btn-save" onclick="saveCfg()">保存并立即生效</button>
    </div>
  </div>
</div>
<script>
const checks=['enabled','reduced_motion','lyrics_enabled','lyrics_bilingual','lyrics_scroll','lyrics_banner'];
const ranges=['lyrics_font_scale','lyrics_anim_ms','lyrics_x','lyrics_y','police_font_scale','police_bg_alpha','police_x','police_y','npc_min_gain','pol_min_gain','hysteresis_ms'];
function showTab(id,el){document.querySelectorAll('.panel').forEach(p=>p.classList.remove('active'));document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));document.getElementById('tab-'+id).classList.add('active');el.classList.add('active');}
function fmt(id,v){if(id.endsWith('_scale'))return Number(v).toFixed(2)+'x';if(id.endsWith('_gain'))return Number(v).toFixed(3);if(id==='police_bg_alpha')return Math.round(Number(v)*100)+'%';return v;}
ranges.forEach(id=>{const el=document.getElementById(id);el.oninput=()=>{document.getElementById('v_'+id).textContent=fmt(id,el.value);};});
function msg(t,err){const el=document.getElementById('toast');el.style.color=err?'#f87171':'#34d399';el.textContent=t;}
async function loadCfg(){
  const r=await fetch('/api/config',{cache:'no-store'});const c=await r.json();
  document.getElementById('ver').textContent=c.version||'v0.10.2';
  checks.forEach(id=>document.getElementById(id).checked=!!c[id]);
  document.getElementById('police_tactical').value=c.police_tactical?'true':'false';
  document.getElementById('lyrics_show_prev').value=c.lyrics_show_prev?'true':'false';
  document.getElementById('lyrics_hide_on_story').value=c.lyrics_hide_on_story?'true':'false';
  document.getElementById('npc_max_lines').value=String(c.npc_max_lines===undefined?1:c.npc_max_lines);
  document.getElementById('menu_combo').value=String(c.menu_combo===undefined?0:c.menu_combo);
  ranges.forEach(id=>{const el=document.getElementById(id);el.value=c[id];document.getElementById('v_'+id).textContent=fmt(id,c[id]);});
}
async function saveCfg(){
  const body={police_tactical:document.getElementById('police_tactical').value==='true',lyrics_show_prev:document.getElementById('lyrics_show_prev').value==='true',lyrics_hide_on_story:document.getElementById('lyrics_hide_on_story').value==='true',npc_max_lines:Number(document.getElementById('npc_max_lines').value),menu_combo:Number(document.getElementById('menu_combo').value)};
  checks.forEach(id=>body[id]=document.getElementById(id).checked);
  ranges.forEach(id=>body[id]=Number(document.getElementById(id).value));
  body.npc_keep_gain=Number((body.npc_min_gain*0.5).toFixed(3));
  body.pol_keep_gain=Number((body.pol_min_gain*0.45).toFixed(3));
  const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
  if(r.ok){msg('已保存并实时热重载生效');loadCfg();}else msg('保存失败',true);
}
async function resetCfg(){
  if(!confirm('确定还原全部参数为默认值？'))return;
  const r=await fetch('/api/reset',{method:'POST'});
  if(r.ok){msg('已还原默认值并立即生效');loadCfg();}
}
async function stopPlugin(){
  if(!confirm('确定安全退出 ViceHUD Native 并卸载所有画面控件？'))return;
  await fetch('/api/stop',{method:'POST'});
  msg('已发送安全退出指令，插件将在 1 秒内清理并关闭');
}
loadCfg().catch(()=>msg('无法连接 PS5 设置服务',true));
</script>
</body>
</html>)HTML";

class WebSettingsServer {
    ViceConfig* shared_cfg_ = nullptr;
    pthread_mutex_t* cfg_mtx_ = nullptr;
    std::atomic<uint32_t>* cfg_gen_ = nullptr;
    volatile sig_atomic_t* stop_flag_ = nullptr;
    const char* cfg_path_ = nullptr;

    pthread_t th_{};
    bool started_ = false;
    int srv_fd_ = -1;

    static void send_resp(int fd, const char* status, const char* ctype, const char* body, size_t len) {
        char hdr[320];
        int hlen = std::snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 %s\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %zu\r\n"
            "Cache-Control: no-store, no-cache, must-revalidate\r\n"
            "Connection: close\r\n\r\n",
            status, ctype, len);
        if (hlen > 0) (void)::send(fd, hdr, static_cast<size_t>(hlen), 0);
        if (body && len > 0) (void)::send(fd, body, len, 0);
    }

    void handle_client(int cfd) {
        timeval tv{};
        tv.tv_sec = 2;
        tv.tv_usec = 0;
        setsockopt(cfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(cfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        char req[4096]{};
        ssize_t n = ::recv(cfd, req, sizeof(req) - 1, 0);
        if (n <= 0) {
            ::close(cfd);
            return;
        }
        std::string s(req, static_cast<size_t>(n));
        size_t hdr_end = s.find("\r\n\r\n");
        std::string body = (hdr_end != std::string::npos) ? s.substr(hdr_end + 4) : std::string{};

        // If POST body arrived in a second TCP packet, read briefly
        if (s.rfind("POST ", 0) == 0 && body.empty()) {
            char extra[2048]{};
            ssize_t n2 = ::recv(cfd, extra, sizeof(extra) - 1, 0);
            if (n2 > 0) body.assign(extra, static_cast<size_t>(n2));
        }

        if (s.rfind("GET /api/config", 0) == 0) {
            pthread_mutex_lock(cfg_mtx_);
            std::string js = shared_cfg_->to_json();
            pthread_mutex_unlock(cfg_mtx_);
            send_resp(cfd, "200 OK", "application/json; charset=utf-8", js.data(), js.size());
        } else if (s.rfind("POST /api/config", 0) == 0) {
            pthread_mutex_lock(cfg_mtx_);
            shared_cfg_->apply_json(body);
            shared_cfg_->save(cfg_path_);
            std::string js = shared_cfg_->to_json();
            pthread_mutex_unlock(cfg_mtx_);
            cfg_gen_->fetch_add(1u, std::memory_order_release);
            send_resp(cfd, "200 OK", "application/json; charset=utf-8", js.data(), js.size());
        } else if (s.rfind("POST /api/reset", 0) == 0) {
            pthread_mutex_lock(cfg_mtx_);
            *shared_cfg_ = ViceConfig{};
            shared_cfg_->save(cfg_path_);
            std::string js = shared_cfg_->to_json();
            pthread_mutex_unlock(cfg_mtx_);
            cfg_gen_->fetch_add(1u, std::memory_order_release);
            send_resp(cfd, "200 OK", "application/json; charset=utf-8", js.data(), js.size());
        } else if (s.rfind("POST /api/stop", 0) == 0) {
            const char* ok = "{\"stopping\":true}";
            send_resp(cfd, "200 OK", "application/json; charset=utf-8", ok, std::strlen(ok));
            *stop_flag_ = 1;
        } else if (s.rfind("GET / ", 0) == 0 || s.rfind("GET /index", 0) == 0) {
            send_resp(cfd, "200 OK", "text/html; charset=utf-8", kSettingsHtml, sizeof(kSettingsHtml) - 1);
        } else {
            const char* nf = "Not Found";
            send_resp(cfd, "404 Not Found", "text/plain", nf, std::strlen(nf));
        }
        ::close(cfd);
    }

    static void* thread_main(void* arg) {
        auto* self = static_cast<WebSettingsServer*>(arg);
        while (!(*self->stop_flag_)) {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(self->srv_fd_, &rfds);
            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 200000; // 200ms poll so exit is instantaneous
            int r = ::select(self->srv_fd_ + 1, &rfds, nullptr, nullptr, &tv);
            if (r > 0 && FD_ISSET(self->srv_fd_, &rfds)) {
                sockaddr_in cli{};
                socklen_t clen = sizeof(cli);
                int cfd = ::accept(self->srv_fd_, reinterpret_cast<sockaddr*>(&cli), &clen);
                if (cfd >= 0) self->handle_client(cfd);
            }
        }
        return nullptr;
    }

public:
    bool start(ViceConfig* cfg, pthread_mutex_t* mtx, std::atomic<uint32_t>* gen,
               volatile sig_atomic_t* stop_flag, const char* cfg_path) {
        shared_cfg_ = cfg;
        cfg_mtx_ = mtx;
        cfg_gen_ = gen;
        stop_flag_ = stop_flag;
        cfg_path_ = cfg_path;

        srv_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (srv_fd_ < 0) return false;
        int opt = 1;
        setsockopt(srv_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(kWebPort);
        if (::bind(srv_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
            ::listen(srv_fd_, 4) != 0) {
            ::close(srv_fd_);
            srv_fd_ = -1;
            return false;
        }
        if (pthread_create(&th_, nullptr, thread_main, this) != 0) {
            ::close(srv_fd_);
            srv_fd_ = -1;
            return false;
        }
        started_ = true;
        return true;
    }

    void stop() {
        if (started_) {
            pthread_join(th_, nullptr);
            started_ = false;
        }
        if (srv_fd_ >= 0) {
            ::close(srv_fd_);
            srv_fd_ = -1;
        }
    }
};

} // namespace vicehud_web
