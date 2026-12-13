#include <Arduino.h>
#include <ArduinoJson.h>
#include <EspSysUtil.h>
#include <config.h>
#include <jarolift.h>
#include <positionModel.h>
#include <shutterPosition.h>
#include <webUI.h>

namespace {
PositionMove moves[16];
constexpr uint32_t COLLECT_MS = 200;
// Two ~101 ms telegrams, pauses, NVS and its 100 ms delay, plus margin.
constexpr uint32_t SEND_BUDGET_MS = 450;
uint32_t collectedAt = 0;
// At most one waiting target per channel; fixed storage, no heap allocation.
struct Target { uint8_t channel, goal; } targets[16];
uint8_t targetCount = 0;
void clearTargets() { targetCount = 0; }
Target popTarget(uint8_t index) {
  const Target next = targets[index];
  for (uint8_t i=index+1; i<targetCount; ++i) targets[i-1] = targets[i];
  --targetCount;
  return next;
}
int8_t positions[16] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
ShutterMotion motion[16] = {};
// Passive endpoint estimates for manual/group/received remote commands (no motor sends).
struct Travel { uint32_t since=0, duration=0; uint8_t target=0; } travel[16];
struct CalibrationSession {
  uint8_t phase = 0, channel = 0, mark = 0; // 1 ready up, 2 up, 3 ready down, 4 down, 5 review
  uint32_t since = 0, lease = 0, token = 0;
  PositionCalibration values;
} cal;
uint32_t lastUpdate = 0;
bool dirty = true;
void setPosition(uint8_t ch, int8_t value, ShutterMotion direction = ShutterMotion::Still) {
  if (positions[ch] == value && motion[ch] == direction) return;
  positions[ch] = value;
  motion[ch] = direction;
  mqttSendPosition(ch, value, direction);
  dirty = true;
}
void setMoving(uint8_t ch, bool up) {
  setPosition(ch, -1, up ? ShutterMotion::Opening : ShutterMotion::Closing);
}

bool previousEnable = false, previousReference = true;
const char *notice = "";

bool send(uint8_t ch, bool up) { return jaroPositionSend(ch, up ? CMD_UP : CMD_DOWN); }
void status() {
  JsonDocument doc;
  doc["type"] = "shutterPosition";
  doc["enabled"] = config.position.enable;
  doc["reference"] = config.position.reference;
  doc["notice"] = notice;
  JsonArray channels = doc["channels"].to<JsonArray>();
  for (uint8_t i=0; i<16; ++i) {
    JsonArray row = channels.add<JsonArray>();
    row.add(config.position.calibration[i].valid()); row.add(positions[i]);
  }
  JsonArray active = doc["moves"].to<JsonArray>();
  const uint32_t now = millis();
  for (const auto &move : moves) if (move.active()) {
    JsonArray row = active.add<JsonArray>();
    row.add(move.channel); row.add(int(move.phase)); row.add(move.target);
    const uint32_t elapsed = now - move.since;
    row.add(move.phase == PositionMove::Reference && elapsed < move.duration
        ? (move.duration - elapsed + 999) / 1000 : 0);
  }
  JsonArray waiting = doc["queue"].to<JsonArray>();
  for (uint8_t i=0; i<targetCount; ++i) {
    JsonArray entry = waiting.add<JsonArray>();
    entry.add(targets[i].channel); entry.add(targets[i].goal);
  }
  JsonObject session = doc["cal"].to<JsonObject>();
  session["phase"] = cal.phase; session["channel"] = cal.channel;
  session["mark"] = cal.mark; session["token"] = cal.token;
  session["elapsed"] = (cal.phase==2 || cal.phase==4) ? (millis()-cal.since)/1000.0f : 0;
  JsonArray times = session["times"].to<JsonArray>();
  for (auto t : cal.values.up) times.add(t);
  for (auto t : cal.values.down) times.add(t);
  webUI.wsUpdateWebJSON(doc);
  dirty = false; lastUpdate = millis();
}
void cancel(bool stopMotor) {
  clearTargets();
  for (auto &move : moves) if (move.active()) {
    if (stopMotor) jaroPositionSend(move.channel, CMD_STOP);
    setPosition(move.channel,-1); move.cancel();
  }
  if (cal.phase) {
    const uint8_t ch=cal.channel; const bool moving=cal.phase==2 || cal.phase==4;
    cal.phase=0; setPosition(ch,-1);
    if (moving && stopMotor) jaroPositionSend(ch, CMD_STOP);
  }
  dirty = true;
}
void failure(const char *key) { notice=key; cancel(true); }
bool available(uint8_t ch) {
  return ch<16 && config.position.enable && config.jaro.ch_enable[ch] && !setupMode &&
         !EspSysUtil::OTA::getInstance().isActive();
}
// All deadlines are less than 2^31 ms away, including across millis() rollover.
PositionMove *nextStop(uint32_t now) {
  PositionMove *first = nullptr;
  for (auto &move : moves) if (move.phase == PositionMove::Target) {
    if (!first || int32_t(move.stopSendAt()-now) < int32_t(first->stopSendAt()-now))
      first = &move;
  }
  return first;
}
bool canStartTarget(uint32_t duration, uint32_t now) {
  // The first telegram's duration roughly cancels the STOP send lead time.
  // Very short moves can only STOP after the blocking start command returns.
  const uint32_t expectedStop = now + (duration > SEND_BUDGET_MS ? duration : SEND_BUDGET_MS);
  for (const auto &move : moves) if (move.phase == PositionMove::Target) {
    const int32_t gap = int32_t(move.stopSendAt() - expectedStop);
    if (gap > -int32_t(SEND_BUDGET_MS) && gap < int32_t(SEND_BUDGET_MS)) return false;
  }
  return true;
}
void startPending(uint32_t now) {
  // Reconsider STOPs after each radio operation.
  if (!targetCount || now-collectedAt < COLLECT_MS) return;
  for (uint8_t i=0; i<targetCount;) {
    const auto next = targets[i];
    const uint8_t ch=next.channel, goal=next.goal;
    if (moves[ch].active()) {++i;continue;}
    if (!available(ch) || !shutterPositionReady(ch)) {
      popTarget(i); notice="unavailable"; dirty=true; continue;
    }
    const auto &calibration = config.position.calibration[ch];
    const bool endpoint = goal==0 || goal==100;
    const bool direct = !config.position.reference && !endpoint;
    PositionMove planned;
    if (direct) {
      const int8_t current=positions[ch];
      if (current<0) {popTarget(i);notice="position_unknown";dirty=true;continue;}
      if (current==goal) {popTarget(i);dirty=true;continue;}
      planned.beginDirect(ch,goal,current,calibration,now);
      if (!canStartTarget(planned.duration, now)) {++i;continue;}
    } else if (!endpoint) {
      planned.begin(ch,goal,calibration,now);
    }
    const bool up = direct ? planned.targetUp() : goal>=50;
    popTarget(i);
    travel[ch].duration=0;
    if (!send(ch, up)) {setPosition(ch,-1);failure("send_failed");return;}
    const uint32_t sentAt=jaroPositionSentAt();
    if (endpoint) {
      // The motor handles the endpoint; no automatic STOP is needed.
      travel[ch]={sentAt,calibration.referenceTime(up),goal};
    } else {
      planned.since=sentAt;
      moves[ch]=planned;
    }
    setMoving(ch, up);
    notice="";dirty=true;return;
  }
}
bool requestTarget(uint8_t ch, uint8_t goal) {
  dirty=true;
  if(!available(ch)) {notice="unavailable";return false;}
  if(cal.phase || jaroCommandsPending()) {notice="busy";return false;}
  if(!shutterPositionReady(ch)) {notice="not_calibrated";return false;}
  if(!config.position.reference && goal>0 && goal<100 && !moves[ch].active() && positions[ch]<0) {
    notice="position_unknown";return false;
  }
  for(uint8_t i=0; i<targetCount; ++i) if(targets[i].channel==ch) {
    targets[i].goal=goal;notice="";return true;
  }
  if(targetCount>=16) {notice="queue_full";return false;}
  if(!targetCount) collectedAt=millis();
  targets[targetCount++]={ch,goal};notice="";
  return true;
}
}

bool shutterPositionReady(uint8_t ch) {
  return ch<16 && config.position.enable && config.jaro.ch_enable[ch] && config.position.calibration[ch].valid();
}
bool shutterPositionTarget(uint8_t ch, const char *payload) {
  if(!payload || !*payload)return false;
  unsigned value=0;
  for(const char *p=payload;*p;++p) {
    if(*p<'0' || *p>'9')return false;
    value=value*10+unsigned(*p-'0');
    if(value>100)return false;
  }
  return requestTarget(ch,static_cast<uint8_t>(value));
}

bool shutterPositionBusy() {
  if (cal.phase || targetCount) return true;
  for (const auto &move : moves) if (move.active()) return true;
  return false;
}
void shutterPositionManual(uint16_t mask, bool stopMotor) {
  // Manual radio commands cancel automation before their potentially long transmission.
  if (shutterPositionBusy()) cancel(stopMotor);
  for (uint8_t i=0;i<16;++i) if(mask & (uint16_t(1)<<i)) {travel[i].duration=0;setPosition(i,-1);}
  notice=""; dirty=true;
}
void shutterPositionRemote(uint16_t mask, JaroCmdType command) {
  // A received command has already changed the motor state. Do not override it.
  if (mask) clearTargets(); // Do not resume queued automation after remote operation.
  for (auto &move : moves) if (move.active() && (mask & (uint16_t(1)<<move.channel))) {
    move.cancel();
  }
  if (cal.phase && (mask & (uint16_t(1)<<cal.channel))) {
    cal.phase=0;
  }
  shutterPositionCommand(mask, command, true);
  dirty=true;
}
void shutterPositionPublish() {
  for(uint8_t ch=0;ch<16;++ch) if(config.jaro.ch_enable[ch]) mqttSendPosition(ch,positions[ch],motion[ch]);
}
void shutterPositionCommand(uint16_t mask, JaroCmdType command, bool fromRemote) {
  if (!fromRemote && *notice) {
    notice = "";
    dirty = true;
  }
  for(uint8_t ch=0;ch<16;++ch) if(mask & (uint16_t(1)<<ch)) {
    auto &t=travel[ch];
    const bool endpoint=command==CMD_UP || command==CMD_DOWN;
    const uint8_t target=command==CMD_UP?100:0;
    // Repeated RF frames of one held button must not keep postponing the endpoint.
    if(fromRemote && endpoint && t.duration && t.target==target)continue;
    t.duration=0;
    if(!endpoint) {setPosition(ch,-1);continue;}
    const auto &calibration=config.position.calibration[ch];
    if(calibration.valid()) {
      t.since=millis();t.target=target;
      t.duration=calibration.referenceTime(command==CMD_UP);
      setMoving(ch, command == CMD_UP);
    } else {
      // Without measured travel times retain the legacy expected-endpoint indication.
      setPosition(ch,target);
    }
  }
}
void shutterPositionInvalidate(uint8_t ch) {
  if(ch>=16)return;
  shutterPositionManual(uint16_t(1)<<ch);
  config.position.calibration[ch]=PositionCalibration{};
}
void shutterPositionWebCommand(const char *payload) {
  JsonDocument req;
  if (deserializeJson(req,payload) || !req.is<JsonObject>()) return;
  const char *action=req["a"] | "";
  if (!strcmp(action,"status")) {status(); return;}
  const uint32_t token=req["token"] | uint32_t(0);
  if (!strcmp(action,"beat")) {if(cal.phase && token==cal.token)cal.lease=millis(); return;}
  if (!strcmp(action,"cancel")) {
    if(cal.phase && token==cal.token) {cancel(true);notice="cancelled";}
    return;
  }
  if (!req["c"].is<unsigned int>() || req["c"].as<unsigned int>()>=16) return;
  const uint8_t ch=req["c"];
  if (!available(ch)) {notice="unavailable";dirty=true;return;}
  if (!strcmp(action,"target")) {
    if (!req["v"].is<unsigned int>() || req["v"].as<unsigned int>()>100) return;
    requestTarget(ch,req["v"].as<uint8_t>());
  } else if (!strcmp(action,"begin")) {
    if(shutterPositionBusy() || jaroCommandsPending() || token==0){notice="busy";dirty=true;return;}
    if (travel[ch].duration) {
      travel[ch].duration = 0;
      setPosition(ch, -1);
    }
    cal=CalibrationSession{};cal.channel=ch;cal.phase=1;cal.token=token;cal.lease=millis();notice="";dirty=true;
  } else if (cal.phase && token==cal.token && ch==cal.channel) {
    cal.lease=millis();
    if (!strcmp(action,"start") && (cal.phase==1 || cal.phase==3)) {
      const bool up=cal.phase==1;
      if(!send(ch,up)){failure("send_failed");return;}
      cal.phase=up?2:4;cal.mark=0;cal.since=jaroPositionSentAt();setMoving(ch,up);
    } else if(!strcmp(action,"mark") && (cal.phase==2 || cal.phase==4)) {
      uint32_t elapsed=millis()-cal.since;
      uint32_t *times=cal.phase==2?cal.values.up:cal.values.down;
      if(elapsed>180000 || (cal.mark && elapsed<=times[cal.mark-1])) {failure("invalid_times");return;}
      times[cal.mark++]=elapsed;
      if(cal.mark==3) {
        if(!jaroPositionSend(ch,CMD_STOP)){failure("send_failed");return;}
        setPosition(ch,cal.phase==2?100:0);cal.phase=cal.phase==2?3:5;cal.mark=0;
      }
    } else if(!strcmp(action,"save") && cal.phase==5) {
      if(!cal.values.valid()){notice="invalid_times";dirty=true;return;}
      config.position.calibration[ch]=cal.values;cal.phase=0;notice="saved";
    }
    dirty=true;
  }
}
void shutterPositionCyclic() {
  const uint32_t now=millis();
  if (previousEnable != config.position.enable || previousReference != config.position.reference) {
    previousEnable=config.position.enable;previousReference=config.position.reference;dirty=true;
  }
  if(shutterPositionBusy() && (!config.position.enable || setupMode || EspSysUtil::OTA::getInstance().isActive())) failure("cancelled");
  bool invalid=cal.phase && !available(cal.channel);
  for (const auto &move : moves) if (move.active() &&
      (!available(move.channel) || !config.position.calibration[move.channel].valid())) invalid=true;
  if(invalid) failure("cancelled");
  if(cal.phase && (now-cal.lease>6000 || ((cal.phase==2 || cal.phase==4) && now-cal.since>180000))) failure("timeout");
  for (auto &move : moves) if (move.active() && move.phase!=PositionMove::Target) {
    const auto previous=move.phase;
    if (move.next(millis())==PositionMove::Complete) setPosition(move.channel,move.target);
    if (previous == PositionMove::Reference && move.phase == PositionMove::Settle)
      setPosition(move.channel, move.referenceUp() ? 100 : 0);
    if (move.phase!=previous) dirty=true;
  }
  for(uint8_t ch=0;ch<16;++ch) {
    auto &t=travel[ch];
    if(t.duration && millis()-t.since>=t.duration) {t.duration=0;setPosition(ch,t.target);}
  }
  const uint32_t dispatchAt=millis();
  auto *stop=nextStop(dispatchAt);
  const int32_t untilStop = stop ? int32_t(stop->stopSendAt()-dispatchAt) : 0;
  if (stop && untilStop<=0) {
    if (jaroPositionSend(stop->channel,CMD_STOP)) {
      setPosition(stop->channel,stop->target);stop->cancel();
    } else failure("send_failed");
    dirty=true;
  } else if (!cal.phase && !jaroCommandsPending() && (!stop || untilStop>int32_t(SEND_BUDGET_MS))) {
    bool started=false;
    for (auto &move : moves) if (move.phase==PositionMove::Settle && dispatchAt-move.since>=600) {
      const auto &calibration = config.position.calibration[move.channel];
      if (!canStartTarget(calibration.timeTo(move.target,move.targetUp()),dispatchAt)) continue;
      if (send(move.channel,move.targetUp())) {
        move.targetStarted(calibration,jaroPositionSentAt());
        setMoving(move.channel, move.targetUp());
      }
      else failure("send_failed");
      dirty=true;started=true;break;
    }
    if (!started) startPending(dispatchAt);
  }
  // All timing stays on the ESP. Browsers only receive a small snapshot once per second.
  if (!EspSysUtil::OTA::getInstance().isActive() && (dirty || (shutterPositionBusy() && millis()-lastUpdate>=1000))) status();
}
