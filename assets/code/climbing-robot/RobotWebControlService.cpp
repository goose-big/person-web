#include "RobotWebControlService.h"

namespace
{
const char ControlPage[] PROGMEM = R"rawliteral(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>DavidGOGOGO Control</title><style>
*{box-sizing:border-box}body{margin:0;background:#f2f5f7;color:#17212b;font-family:Arial,sans-serif;text-align:center}.panel{max-width:430px;margin:32px auto;padding:26px;background:#fff;border:1px solid #d7dee4;border-radius:8px}h1{margin:0 0 7px;font-size:25px}.status{color:#52616d;margin:0 0 23px}.controls{display:grid;grid-template-columns:repeat(3,1fr);gap:11px}button{height:64px;border:0;border-radius:7px;background:#1677c8;color:#fff;font-size:17px;font-weight:bold;cursor:pointer}button:active{background:#0d568f}.empty{visibility:hidden}.stop{background:#b53737}.switchRow{display:flex;justify-content:space-between;align-items:center;margin-top:23px;padding-top:18px;border-top:1px solid #e2e7eb;text-align:left;font-weight:bold}input{width:23px;height:23px}.hint{font-size:13px;color:#66747e;margin:18px 0 0}</style></head><body>
<main class="panel"><h1>DavidGOGOGO</h1><p class="status" id="status">Ready</p><section class="controls">
<span class="empty"></span><button onpointerdown="sendCommand('forward')">Forward</button><span class="empty"></span>
<button onpointerdown="sendCommand('left')">Left</button><button class="stop" onclick="sendCommand('stop')">Stop</button><button onpointerdown="sendCommand('right')">Right</button>
<span class="empty"></span><button onpointerdown="sendCommand('backward')">Backward</button><span class="empty"></span>
</section><label class="switchRow">Automatic obstacle avoidance <input id="auto" type="checkbox" onchange="sendCommand(this.checked?'autoOn':'autoOff')"></label><p class="hint">ESP32-S3 onboard LED test mode</p></main>
<script>function sendCommand(command){fetch('/api/control?command='+command).then(r=>r.json()).then(data=>{document.getElementById('status').textContent=data.message;document.getElementById('auto').checked=data.autoAvoidance}).catch(()=>document.getElementById('status').textContent='Connection lost')}</script>
</body></html>
)rawliteral";
}

void RobotWebControlService::begin(
    RobotRemoteControl &remote_control,
    const IPAddress &access_point_ip)
{
    remote_control_ = &remote_control;
    control_page_url_ = "http://" + access_point_ip.toString() + "/";

    dns_server_.start(dns_port_, "*", access_point_ip);
    web_server_.on("/", HTTP_GET, [this]() { SendControlPage(); });
    web_server_.on("/api/control", HTTP_GET, [this]() { HandleControlCommand(); });
    web_server_.onNotFound([this]() { RedirectToControlPage(); });
    web_server_.begin();
}

void RobotWebControlService::Update()
{
    dns_server_.processNextRequest();
    web_server_.handleClient();
}

void RobotWebControlService::HandleControlCommand()
{
    if (!web_server_.hasArg("command"))
    {
        web_server_.send(400, "application/json", "{\"message\":\"Missing command\"}");
        return;
    }

    const String command = web_server_.arg("command");
    if (command == "forward")
        remote_control_->Robot_ForwardControl();
    else if (command == "backward")
        remote_control_->Robot_BackwardControl();
    else if (command == "left")
        remote_control_->Robot_LeftControl();
    else if (command == "right")
        remote_control_->Robot_RightControl();
    else if (command == "stop")
        remote_control_->Robot_Stop();
    else if (command == "autoOn")
        remote_control_->SetAutoObstacleAvoidance(true);
    else if (command == "autoOff")
        remote_control_->SetAutoObstacleAvoidance(false);
    else
    {
        web_server_.send(400, "application/json", "{\"message\":\"Unknown command\"}");
        return;
    }

    const bool is_auto_avoidance_enabled = remote_control_->IsAutoObstacleAvoidanceEnabled();
    const String response = "{\"message\":\"" + String(remote_control_->GetMotionName()) +
                            " | Auto avoidance: " + (is_auto_avoidance_enabled ? "ON" : "OFF") +
                            "\",\"autoAvoidance\":" + (is_auto_avoidance_enabled ? "true" : "false") + "}";
    web_server_.send(200, "application/json", response);
}

void RobotWebControlService::SendControlPage()
{
    web_server_.send_P(200, "text/html", ControlPage);
}

void RobotWebControlService::RedirectToControlPage()
{
    web_server_.sendHeader("Location", control_page_url_, true);
    web_server_.send(302, "text/plain", "");
}
