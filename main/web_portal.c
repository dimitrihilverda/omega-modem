#include "web_portal.h"
#include "configuration.h"
#include "serial_transport.h"
#include "usb_ethernet.h"
#include "status.h"
#include "wifi_manager.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_app_desc.h"
#include "lwip/sockets.h"

static const char *TAG = "web";

static const char PAGE[] =
"<!DOCTYPE html><html lang=en><head><meta charset=utf-8>"
"<meta name=viewport content='width=device-width,initial-scale=1'>"
"<title>OMEGA Modem</title><style>"
/* The OMEGA house style (NEO), the same as the web app of OMEGA-Floppy. */
":root{--bg:#081021;--bar:#080C19;--card:#101831;--line:#42598C;--txt:#EFF3FF;--dim:#94A2BD;"
"--accent:#F7B231;--ok:#52D27B;--danger:#FF6B6B}*{box-sizing:border-box}"
"body{font:14px/1.4 Inter,system-ui,'Segoe UI',Roboto,sans-serif;margin:0;background:var(--bg) "
"linear-gradient(160deg,#081021,#0d1529) fixed;color:var(--txt);min-height:100vh}"
"header{position:sticky;top:0;display:flex;align-items:center;gap:16px;padding:8px 16px;min-height:56px;"
"background:var(--bar);border-bottom:1px solid var(--line)}header b{font-size:18px;font-weight:600;display:block}"
"header small{color:var(--dim);font-size:12px}.logo{height:28px;flex:none;color:var(--accent)}"
"#dot{width:10px;height:10px;border-radius:50%;background:#F78E31;flex:none}#sig{margin-left:auto;color:var(--dim);font-size:12px}#dot.on{background:var(--ok)}"
"main{max-width:46rem;margin:auto;padding:16px}"
"section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:16px;margin-bottom:16px}"
"h2{font-size:12px;font-weight:400;text-transform:uppercase;letter-spacing:.06em;color:var(--dim);margin:0 0 8px}"
"table{border-collapse:collapse;width:100%}td{padding:8px 0;border-bottom:1px solid #42598C66}"
"tr:last-child td{border:0}td:first-child{color:var(--dim);width:45%}"
"pre{white-space:pre-wrap;word-break:break-all;font-size:12px;background:var(--bar);margin:0;"
"padding:8px;border-radius:8px;max-height:18rem;overflow:auto}"
"input,select,button{font:inherit;color:inherit;min-height:48px;padding:0 16px;margin:0 0 8px;width:100%;"
"border:1px solid var(--line);border-radius:8px;background:var(--bar)}"
"button{background:none;cursor:pointer}button.go{background:var(--accent);border-color:var(--accent);color:var(--bar);font-weight:600}"
"label{display:flex;align-items:center;gap:8px;color:var(--dim);margin-bottom:8px}label input{width:20px;min-height:20px;margin:0}"
".ok{color:var(--ok)}.bad{color:var(--danger)}</style></head><body>"
"<header><svg class=logo viewBox='0 0 300 74' role=img aria-label=OMEGAWARE><path fill-rule=evenodd fill=currentColor d='"
"M19 0L19 1L16 1L16 2L13 2L13 3L12 3L12 4L10 4L10 5L9 5L9 6L8 6L8 7L7 7L7 8L6 8L6 9L5 9L5 10L4 10L4 12L3 12L3 1"
"3L2 13L2 16L1 16L1 19L0 19L0 29L1 29L1 32L2 32L2 35L3 35L3 36L4 36L4 38L5 38L5 39L6 39L6 40L7 40L7 41L8 41L8 4"
"2L9 42L9 43L10 43L10 44L12 44L12 45L14 45L14 46L16 46L16 47L20 47L20 48L28 48L28 47L32 47L32 46L34 46L34 45L36"
" 45L36 44L38 44L38 43L39 43L39 42L40 42L40 41L41 41L41 40L42 40L42 39L43 39L43 38L44 38L44 37L45 37L45 35L46 3"
"5L46 33L47 33L47 30L48 30L48 18L47 18L47 15L46 15L46 13L45 13L45 11L44 11L44 10L43 10L43 9L42 9L42 7L41 7L41 6"
"L39 6L39 5L38 5L38 4L37 4L37 3L35 3L35 2L32 2L32 1L29 1L29 0ZM55 0L55 48L67 48L67 12L79 12L79 29L96 29L96 28L9"
"7 28L97 12L109 12L109 48L121 48L121 0ZM141 0L141 12L177 12L177 0ZM191 0L191 48L240 48L240 18L216 18L216 28L215"
" 28L215 29L216 29L216 30L228 30L228 36L203 36L203 12L240 12L240 0ZM275 0L274 0L274 2L273 2L273 4L272 4L272 5L2"
"71 5L271 7L270 7L270 9L269 9L269 11L268 11L268 13L267 13L267 15L266 15L266 17L265 17L265 19L264 19L264 21L263 "
"21L263 22L262 22L262 24L261 24L261 26L260 26L260 28L259 28L259 30L258 30L258 32L257 32L257 34L256 34L256 36L25"
"5 36L255 38L254 38L254 40L253 40L253 41L252 41L252 43L251 43L251 45L250 45L250 48L284 48L284 47L283 47L283 45L"
"282 45L282 43L281 43L281 41L280 41L280 39L279 39L279 37L278 37L278 36L269 36L269 32L270 32L270 30L271 30L271 2"
"8L272 28L272 26L273 26L273 24L276 24L276 26L277 26L277 28L278 28L278 30L279 30L279 32L280 32L280 34L281 34L281"
" 36L282 36L282 38L283 38L283 39L284 39L284 41L285 41L285 43L286 43L286 45L287 45L287 47L288 47L288 48L300 48L3"
"00 47L299 47L299 45L298 45L298 43L297 43L297 41L296 41L296 39L295 39L295 37L294 37L294 36L293 36L293 34L292 34"
"L292 32L291 32L291 30L290 30L290 28L289 28L289 26L288 26L288 24L287 24L287 22L286 22L286 21L285 21L285 19L284 "
"19L284 17L283 17L283 15L282 15L282 13L281 13L281 11L280 11L280 9L279 9L279 8L278 8L278 6L277 6L277 4L276 4L276"
" 2L275 2ZM21 12L27 12L27 13L30 13L30 14L31 14L31 15L33 15L33 17L34 17L34 18L35 18L35 20L36 20L36 28L35 28L35 3"
"0L34 30L34 31L33 31L33 32L32 32L32 33L31 33L31 34L30 34L30 35L27 35L27 36L21 36L21 35L19 35L19 34L17 34L17 33L"
"16 33L16 32L15 32L15 31L14 31L14 29L13 29L13 27L12 27L12 21L13 21L13 18L14 18L14 17L15 17L15 16L16 16L16 15L17"
" 15L17 14L18 14L18 13L21 13ZM141 18L141 30L143 30L143 29L147 29L147 30L150 30L150 28L154 28L154 30L155 30L155 "
"29L156 29L156 28L157 28L157 26L158 26L158 25L155 25L155 26L152 26L152 23L150 23L150 19L156 19L156 18ZM159 18L1"
"59 24L161 24L161 22L164 22L164 25L163 25L163 27L165 27L165 24L168 24L168 25L169 25L169 26L171 26L171 25L176 25"
"L176 28L173 28L173 29L172 29L172 30L177 30L177 22L175 22L175 19L177 19L177 18L166 18L166 21L162 21L162 20L161 "
"20L161 18ZM168 19L171 19L171 22L168 22ZM142 22L145 22L145 25L142 25ZM141 36L141 47L142 47L142 48L177 48L177 36"
"ZM194 57L194 58L193 58L193 60L192 60L192 61L191 61L191 62L190 62L190 63L187 63L187 58L186 58L186 59L185 59L185"
" 60L184 60L184 62L183 62L183 63L182 63L182 64L179 64L179 58L173 58L173 74L177 74L177 71L178 71L178 70L181 70L1"
"81 73L184 73L184 72L185 72L185 71L186 71L186 70L187 70L187 69L188 69L188 67L189 67L189 66L191 66L191 64L192 64"
"L192 63L193 63L193 62L194 62L194 61L195 61L195 60L196 60L196 59L197 59L197 57ZM211 60L211 62L209 62L209 64L208"
" 64L208 65L207 65L207 66L206 66L206 67L205 67L205 68L204 68L204 69L203 69L203 71L202 71L202 72L201 72L201 74L2"
"13 74L213 60ZM229 60L229 61L228 61L228 63L227 63L227 65L226 65L226 68L225 68L225 70L224 70L224 74L233 74L233 7"
"1L234 71L234 68L235 68L235 67L236 67L236 66L237 66L237 63L236 63L236 61L234 61L234 60ZM250 60L250 61L249 61L24"
"9 62L248 62L248 65L247 65L247 67L246 67L246 69L245 69L245 72L244 72L244 73L252 73L252 72L251 72L251 68L254 68L"
"254 66L253 66L253 63L254 63L254 62L257 62L257 61L255 61L255 60Z"
"'/></svg><div><b>OMEGA Modem</b><small id=sub>TheA1200</small></div><span id=sig></span><span id=dot></span></header><main>"
"<section><h2>Status</h2><table id=st></table></section>"
"<section><h2>Home Wi-Fi</h2>"
"<button type=button id=find onclick=scan()>Search for networks</button>"
"<form method=post action=/wifi>"
"<select id=nets onchange=\"ssid.value=this.value\"><option value=''>Choose a network&hellip;</option></select>"
"<input id=ssid name=ssid placeholder='Network name (SSID)' maxlength=32 required>"
"<input id=pass name=pass type=password placeholder='Password (empty = open network)' maxlength=63>"
"<label><input type=checkbox onchange=\"pass.type=this.checked?'text':'password'\">Show the password</label>"
"<button class=go>Save and restart</button></form></section>"
"<section><h2>Update</h2><p>Version <b id=ver></b>. Choose <b>omega-modem-app.bin</b>. The network settings stay.</p>"
"<input id=fw type=file accept=.bin><button class=go type=button onclick=update(this)>Update and restart</button><p id=upd></p></section>"
"<section><h2>Last bytes from the Amiga (hex)</h2><pre id=hex></pre></section>"
"<section><h2>Log</h2><pre id=log></pre></section>"
"</main><script>"
"function row(k,v,c){return '<tr><td>'+k+'</td><td'+(c?' class='+c:'')+'>'+v+'</td></tr>'}"
"function esc(s){return String(s).replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'}[c]))}"
"async function poll(){try{const s=await(await fetch('/status')).json();"
"let h=row('Wi-Fi uplink',s.ssid?esc(s.ssid)+(s.wifi?' &middot; '+s.ip+' &middot; '+s.rssi+' dBm':' &middot; not connected'):'not set up yet',s.wifi?'ok':'bad')"
"+row('USB host (TheA1200)',s.usb_host?'connected':'not connected',s.usb_host?'ok':'bad')"
"+row('PPP',s.ppp_up?'online, Amiga = '+s.peer:'waiting for MiamiDX ('+s.phase+')',s.ppp_up?'ok':'')"
"+row('PPP sessions',s.sessions)"
"+row('From Amiga / to Amiga',s.rx+' / '+s.tx+' bytes')"
"+row('Dropped (host was not reading)',s.dropped+' bytes')"
"+row('XOFF received',s.xoff_count+(s.xoff?' (held now)':''))"
"+row('Speed to the Amiga now',(s.rate/1024).toFixed(1)+' KB/s')"
"+row('USB network card',s.eth?(s.eth_peer?'in use, Linux = '+s.eth_peer:'found by Linux, no address yet'):'not in use (needs network drivers in Linux)',s.eth_peer?'ok':'')"
"+(s.eth?row('From / to Linux',s.eth_rx+' / '+s.eth_tx+' bytes'+(s.eth_dropped?', '+s.eth_dropped+' packets dropped':'')):'')"
"+row('Last byte',s.last_rx<0?'nothing yet':s.last_rx+' s ago')"
"+row('Uptime',s.uptime+' s');"
"dot.title=s.wifi?'Wi-Fi '+s.rssi+' dBm':'';sig.textContent=s.wifi?s.rssi+' dBm':'';"
"dot.className=s.wifi?'on':'';sub.innerHTML='TheA1200 &middot; '+(s.ppp_up||s.eth_peer?'Amiga online':s.wifi?'waiting for the Amiga':'no Wi-Fi');"
"ver.textContent=s.version;st.innerHTML=h;hex.textContent=s.hex;log.textContent=s.log;log.scrollTop=1e9}catch(e){}}"
"async function scan(){nets.innerHTML='<option>Searching&hellip;</option>';"
"try{const l=await(await fetch('/scan')).json();nets.innerHTML='<option value=\"\">Choose a network ('+l.length+')</option>'+"
"l.map(n=>'<option value=\"'+esc(n.ssid).replace(/\"/g,'&quot;')+'\">'+esc(n.ssid)+' ('+n.rssi+' dBm'+(n.open?', open':'')+')</option>').join('')}"
"catch(e){nets.innerHTML='<option>Search failed</option>'}}"
"async function update(b){const f=fw.files[0];if(!f)return;b.disabled=true;upd.textContent='Sending, do not switch off...';"
"try{const r=await fetch('/update',{method:'POST',headers:{'X-Omega':'1'},body:f});upd.textContent=await r.text()}"
"catch(e){upd.textContent='Failed: '+e.message}b.disabled=false}"
"poll();setInterval(poll,2000)</script></body></html>";

/* Append s to out as JSON string content. Returns the new length. */
static size_t json_esc(char *out, size_t pos, size_t cap, const char *s, size_t n)
{
    for (size_t i = 0; i < n && pos + 7 < cap; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') {
            out[pos++] = '\\';
            out[pos++] = (char)c;
        } else if (c == '\n') {
            out[pos++] = '\\';
            out[pos++] = 'n';
        } else if (c < 0x20 || c == 0x7f) {     /* UTF-8 passes through */
            pos += (size_t)snprintf(out + pos, cap - pos, "\\u%04x", c);
        } else {
            out[pos++] = (char)c;
        }
    }
    out[pos] = '\0';
    return pos;
}

static esp_err_t h_root(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, PAGE, sizeof(PAGE) - 1);
}

static esp_err_t h_status(httpd_req_t *req)
{
    const size_t cap = 12 * 1024;
    char *out = malloc(cap);
    char *tmp = malloc(4097);
    if (!out || !tmp) {
        free(out);
        free(tmp);
        return httpd_resp_send_500(req);
    }

    char ip[16] = "-";
    esp_netif_t *sta = wifi_manager_netif();
    esp_netif_ip_info_t info;
    if (sta && wifi_manager_is_connected() &&
        esp_netif_get_ip_info(sta, &info) == ESP_OK) {
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));
    }
    int64_t now = esp_timer_get_time();
    long last = g_status.last_rx_us ? (long)((now - g_status.last_rx_us) / 1000000) : -1;

    size_t p = (size_t)snprintf(out, cap, "{\"version\":\"%s\",\"ssid\":\"",
        esp_app_get_description()->version);
    const char *ssid = wifi_manager_ssid();
    p = json_esc(out, p, cap, ssid, strlen(ssid));
    p += (size_t)snprintf(out + p, cap - p,
        "\",\"wifi\":%s,\"ip\":\"%s\",\"rssi\":%d,\"usb_host\":%s,"
        "\"ppp_up\":%s,\"peer\":\"%s\",\"phase\":\"%s\",\"sessions\":%lu,"
        "\"rx\":%lu,\"tx\":%lu,\"dropped\":%lu,\"xoff\":%s,\"xoff_count\":%lu,"
        "\"eth\":%s,\"eth_peer\":\"%s\",\"eth_rx\":%lu,\"eth_tx\":%lu,\"eth_rx_n\":%lu,\"eth_tx_n\":%lu,\"eth_dropped\":%lu,"
        "\"last_rx\":%ld,\"baud\":%lu,\"rate\":%lu,\"heap\":%lu,\"uptime\":%lld,\"hex\":\"",
        wifi_manager_is_connected() ? "true" : "false", ip, wifi_manager_rssi(),
        serial_transport_host_connected() ? "true" : "false",
        g_status.ppp_up ? "true" : "false", CONFIG_THEA_PPP_PEER_IP,
        g_status.ppp_phase ? g_status.ppp_phase : "-",
        (unsigned long)g_status.ppp_sessions,
        (unsigned long)g_status.usb_rx_bytes, (unsigned long)g_status.usb_tx_bytes,
        (unsigned long)g_status.usb_tx_dropped, g_status.xoff ? "true" : "false",
        (unsigned long)g_status.xoff_count,
        g_status.eth_live ? "true" : "false", usb_ethernet_peer(),
        (unsigned long)g_status.eth_rx_bytes, (unsigned long)g_status.eth_tx_bytes,
        (unsigned long)g_status.eth_rx_frames, (unsigned long)g_status.eth_tx_frames,
        (unsigned long)g_status.eth_dropped, last,
        (unsigned long)g_status.baud, (unsigned long)g_status.rate,
        (unsigned long)esp_get_free_heap_size(), (long long)(now / 1000000));

    uint8_t rx[256];
    size_t n = status_rx_copy(rx, sizeof(rx));
    for (size_t i = 0; i < n && p + 4 < cap; i++) {
        p += (size_t)snprintf(out + p, cap - p, "%02x%s", rx[i],
                              (i % 16 == 15) ? "\\n" : " ");
    }
    p += (size_t)snprintf(out + p, cap - p, "\",\"log\":\"");
    n = status_log_copy(tmp, 4097);
    p = json_esc(out, p, cap, tmp, n);
    snprintf(out + p, cap - p, "\"}");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t r = httpd_resp_sendstr(req, out);
    free(out);
    free(tmp);
    return r;
}

static esp_err_t h_scan(httpd_req_t *req)
{
    wifi_mode_t mode;
    esp_wifi_get_mode(&mode);
    if (mode == WIFI_MODE_AP) {
        esp_wifi_set_mode(WIFI_MODE_APSTA);   /* scanning needs the STA side */
    }
    wifi_scan_config_t sc = { .show_hidden = false };
    esp_err_t err = esp_wifi_scan_start(&sc, true);
    /* The radio refuses to scan while it tries to join the home network. Stop
     * that try; the Wi-Fi manager starts a new one by itself. */
    for (int i = 0; i < 5 && err == ESP_ERR_WIFI_STATE; i++) {
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(200));
        err = esp_wifi_scan_start(&sc, true);
    }
    uint16_t count = 20;
    wifi_ap_record_t *recs = calloc(count, sizeof(*recs));
    if (err == ESP_OK && recs) {
        esp_wifi_scan_get_ap_records(&count, recs);
    } else {
        count = 0;
    }
    if (mode == WIFI_MODE_AP) {
        esp_wifi_set_mode(WIFI_MODE_AP);
    }

    char *out = malloc(3072);
    if (!out) {
        free(recs);
        return httpd_resp_send_500(req);
    }
    size_t p = 0;
    out[p++] = '[';
    for (int i = 0; i < count && p < 2900; i++) {
        if (!recs[i].ssid[0]) {
            continue;
        }
        p += (size_t)snprintf(out + p, 3072 - p, "%s{\"ssid\":\"", p > 1 ? "," : "");
        p = json_esc(out, p, 3072, (const char *)recs[i].ssid,
                     strlen((const char *)recs[i].ssid));
        p += (size_t)snprintf(out + p, 3072 - p, "\",\"rssi\":%d,\"open\":%s}",
                              recs[i].rssi,
                              recs[i].authmode == WIFI_AUTH_OPEN ? "true" : "false");
    }
    snprintf(out + p, 3072 - p, "]");
    free(recs);
    httpd_resp_set_type(req, "application/json");
    esp_err_t r = httpd_resp_sendstr(req, out);
    free(out);
    return r;
}

/* Decode one application/x-www-form-urlencoded field into out. */
static void form_field(const char *body, const char *key, char *out, size_t cap)
{
    out[0] = '\0';
    size_t klen = strlen(key);
    const char *p = body;
    while (p && *p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            p += klen + 1;
            size_t o = 0;
            while (*p && *p != '&' && o + 1 < cap) {
                if (*p == '+') {
                    out[o++] = ' ';
                    p++;
                } else if (*p == '%' && isxdigit((unsigned char)p[1]) &&
                           isxdigit((unsigned char)p[2])) {
                    char hx[3] = { p[1], p[2], 0 };
                    out[o++] = (char)strtol(hx, NULL, 16);
                    p += 3;
                } else {
                    out[o++] = *p++;
                }
            }
            out[o] = '\0';
            return;
        }
        p = strchr(p, '&');
        if (p) {
            p++;
        }
    }
}

static void restart_cb(void *arg)
{
    esp_restart();
}

static void restart_soon(void)
{
    static esp_timer_handle_t t;
    const esp_timer_create_args_t a = { .callback = restart_cb, .name = "restart" };
    if (!t && esp_timer_create(&a, &t) == ESP_OK) {
        esp_timer_start_once(t, 1500 * 1000);
    }
}

static esp_err_t h_wifi(httpd_req_t *req)
{
    char body[512];
    int len = req->content_len < (int)sizeof(body) - 1 ? req->content_len
                                                       : (int)sizeof(body) - 1;
    int got = 0;
    while (got < len) {
        int r = httpd_req_recv(req, body + got, len - got);
        if (r <= 0) {
            return httpd_resp_send_500(req);
        }
        got += r;
    }
    body[got] = '\0';

    char ssid[33], pass[64];
    form_field(body, "ssid", ssid, sizeof(ssid));
    form_field(body, "pass", pass, sizeof(pass));
    esp_err_t err = configuration_save_wifi(ssid, pass);
    memset(pass, 0, sizeof(pass));
    memset(body, 0, sizeof(body));

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    if (err != ESP_OK) {
        return httpd_resp_sendstr(req,
            "<meta charset=utf-8><p>Could not save: check the network name "
            "(1 to 32 characters). <a href=/>Back</a>");
    }
    httpd_resp_sendstr(req,
        "<meta charset=utf-8><meta http-equiv=refresh content='12;url=/'>"
        "<p>Saved. The modem restarts and joins the network. "
        "This page stays available on the network " CONFIG_THEA_AP_SSID
        " at 192.168.4.1.");
    restart_soon();
    return ESP_OK;
}

/* The program over Wi-Fi: the body is omega-modem-app.bin. Only from the home
 * network, because everyone nearby knows the password of our own, and only with
 * a header that a page of another site cannot send. */
static esp_err_t h_update(httpd_req_t *req)
{
    char h[4];
    struct sockaddr_in6 me;
    socklen_t ml = sizeof(me);
    esp_netif_ip_info_t sta;
    esp_netif_t *n = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    bool home = n && esp_netif_get_ip_info(n, &sta) == ESP_OK && sta.ip.addr &&
                getsockname(httpd_req_to_sockfd(req), (struct sockaddr *)&me, &ml) == 0;
    if (home) {
        uint32_t ip = me.sin6_family == AF_INET ? ((struct sockaddr_in *)&me)->sin_addr.s_addr
                                                : me.sin6_addr.un.u32_addr[3];
        home = ip == sta.ip.addr;
    }
    if (!home || httpd_req_get_hdr_value_str(req, "X-Omega", h, sizeof(h)) != ESP_OK) {
        httpd_resp_set_status(req, "403 Forbidden");
        return httpd_resp_sendstr(req, "Updates work only from your own network.");
    }
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    esp_ota_handle_t ota;
    static char buf[2048];
    int left = req->content_len;
    esp_err_t err = !part || left < 100000 || left > (int)part->size ? ESP_ERR_INVALID_SIZE
                    : esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &ota);
    bool begun = err == ESP_OK;
    for (int quiet = 0; err == ESP_OK && left > 0;) {
        int got = httpd_req_recv(req, buf, left < (int)sizeof(buf) ? left : (int)sizeof(buf));
        if (got == HTTPD_SOCK_ERR_TIMEOUT && ++quiet < 4) {
            continue;
        }
        if (got <= 0) {
            err = ESP_FAIL;
            break;
        }
        quiet = 0;
        left -= got;
        err = esp_ota_write(ota, buf, got);
    }
    if (err == ESP_OK) {
        begun = false;
        err = esp_ota_end(ota);         /* checks the whole image */
    }
    if (begun) {
        esp_ota_abort(ota);
    }
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(part);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Update refused: %s", esp_err_to_name(err));
        httpd_resp_set_status(req, "400 Bad Request");
        httpd_resp_set_hdr(req, "Connection", "close");
        httpd_resp_sendstr(req, "Not updated: the file is not complete or not for this modem.");
        return ESP_FAIL;                /* the rest of the body is still on its way */
    }
    httpd_resp_sendstr(req, "Updated. The modem restarts. Switch TheA1200 off and on afterwards.");
    restart_soon();
    return ESP_OK;
}

esp_err_t web_portal_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 6144;
    httpd_handle_t srv = NULL;
    esp_err_t err = httpd_start(&srv, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed: %s", esp_err_to_name(err));
        return err;
    }
    const httpd_uri_t uris[] = {
        { .uri = "/",       .method = HTTP_GET,  .handler = h_root },
        { .uri = "/status", .method = HTTP_GET,  .handler = h_status },
        { .uri = "/scan",   .method = HTTP_GET,  .handler = h_scan },
        { .uri = "/wifi",   .method = HTTP_POST, .handler = h_wifi },
        { .uri = "/update", .method = HTTP_POST, .handler = h_update },
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        httpd_register_uri_handler(srv, &uris[i]);
    }
    ESP_LOGI(TAG, "Status page on http://192.168.4.1/");
    return ESP_OK;
}
