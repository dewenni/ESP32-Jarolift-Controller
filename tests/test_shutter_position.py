"""Host integration test of the actual position controller, with fake clock/radio/WebUI."""
from pathlib import Path
import subprocess
import tempfile
from host_helpers import arduino_json_headers
ROOT = Path(__file__).resolve().parents[1]
HEADERS = {
    'Arduino.h': '#pragma once\n#include <cstdint>\n#include <cstring>\nuint32_t millis();\n',
    'EspSysUtil.h': '#pragma once\nnamespace EspSysUtil { struct OTA { static OTA &getInstance(); bool active=false; bool isActive() {return active;} }; }\n',
    'config.h': '#pragma once\n#include <positionModel.h>\nstruct Config {struct {bool enable=false; bool reference=true; PositionCalibration calibration[16];} position; struct {bool ch_enable[16]={};} jaro;};\nextern Config config; extern bool setupMode;\n',
    'jarolift.h': '#pragma once\n#include <cstdint>\nenum JaroCmdType {CMD_UP,CMD_DOWN,CMD_STOP,CMD_SHADE};\nenum class ShutterMotion : uint8_t { Still, Opening, Closing };\nvoid mqttSendPosition(uint8_t,int8_t,ShutterMotion); bool jaroPositionSend(uint8_t,JaroCmdType); bool jaroPositionGroupSend(uint16_t,JaroCmdType); uint32_t jaroPositionSentAt(); bool jaroCommandsPending();\n',
    'webUI.h': '#pragma once\n#include <ArduinoJson.h>\n#include <string>\nstruct Web {std::string data; void wsUpdateWebJSON(JsonDocument &doc) {data.clear();serializeJson(doc,data);}};extern Web webUI;\n',
}
MAIN = r'''
#include <Arduino.h>
#include <EspSysUtil.h>
#include <config.h>
#include <jarolift.h>
#include <webUI.h>
#include <shutterPosition.h>
#include <cassert>
#include <utility>
#include <vector>
#include <cstdio>
uint32_t clockMs=1000, lastTx=0; bool radioOK=true, queued=false;
Config config; bool setupMode=false; Web webUI;
struct Tx {uint16_t mask;JaroCmdType cmd;uint32_t start,first;bool group;};
std::vector<Tx> sent;
using Report = std::pair<int, ShutterMotion>;
std::vector<std::pair<uint8_t, Report>> mqttPositions;
void mqttSendPosition(uint8_t ch, int8_t position, ShutterMotion motion) {
 mqttPositions.push_back({ch, {position, motion}});
}
std::vector<Report> reports(uint8_t channel, size_t from) {
 std::vector<Report> result;
 for (; from < mqttPositions.size(); ++from) {
   const auto &entry = mqttPositions[from];
   if (entry.first == channel) result.push_back(entry.second);
 }
 return result;
}
uint32_t millis(){return clockMs;}
EspSysUtil::OTA &EspSysUtil::OTA::getInstance(){static OTA ota;return ota;}
bool transmit(uint16_t mask,JaroCmdType cmd,bool group){
 assert(mask);lastTx=clockMs+101;sent.push_back({mask,cmd,clockMs,lastTx,group});
 clockMs+=340;return radioOK;
}
bool jaroPositionSend(uint8_t ch,JaroCmdType cmd){assert(ch<16);return transmit(uint16_t(1)<<ch,cmd,false);}
bool jaroPositionGroupSend(uint16_t mask,JaroCmdType cmd){return transmit(mask,cmd,true);}
uint32_t jaroPositionSentAt(){return lastTx;}
bool jaroCommandsPending(){return queued;}
void command(const char *text){shutterPositionWebCommand(text);shutterPositionCyclic();}
JsonDocument state(){shutterPositionWebCommand(R"({"a":"status"})");JsonDocument d;assert(!deserializeJson(d,webUI.data));return d;}
void runFor(uint32_t ms){const uint32_t since=clockMs;while(clockMs-since<ms){const uint32_t left=ms-(clockMs-since);clockMs+=left<5?left:5;shutterPositionCyclic();}}
void target(){assert(shutterPositionTarget(0,"25"));runFor(550);}
void begin(){command(R"({"a":"begin","c":0,"token":7})");}
void start(){command(R"({"a":"start","c":0,"token":7})");}
void markAt(uint32_t t){clockMs=t;command(R"({"a":"mark","c":0,"token":7})");}
int main(){
 config.position.enable=true;
 const PositionCalibration calibration{{2400,15800,28600},{12200,26400,29800}};
 for(uint8_t ch=0;ch<16;++ch){config.jaro.ch_enable[ch]=true;config.position.calibration[ch]=calibration;}
 // Received commands share estimates offline; repeated frames do not postpone endpoints.
 shutterPositionRemote(1,CMD_UP);clockMs+=1000;shutterPositionRemote(1,CMD_UP);
 clockMs=1000+calibration.referenceTime(true);shutterPositionCyclic();assert(state()["channels"][0][1]==100 && mqttPositions.back().second.first==100);
 shutterPositionRemote(1,CMD_STOP);runFor(40000);assert(state()["channels"][0][1]==-1);
 shutterPositionCommand(3,CMD_DOWN);runFor(32000);assert(state()["channels"][0][1]==0 && state()["channels"][1][1]==0);
 shutterPositionPublish();assert(mqttPositions.back().second.first==-1);
 auto n=sent.size();
 for(const char *bad : {"", "offline", "-1", "+25", "25.5", " 25", "25x", "101", "9999999999"}) assert(!shutterPositionTarget(0,bad));
 assert(!shutterPositionTarget(16,"25"));assert(sent.size()==n);
 config.position.enable=false;assert(!shutterPositionTarget(0,"25"));config.position.enable=true;
 config.position.calibration[0]={};assert(!shutterPositionTarget(0,"25"));config.position.calibration[0]=calibration;
 queued=true;assert(!shutterPositionTarget(0,"25"));queued=false;
 command(R"({"a":"target","c":0,"v":101})");command(R"({"a":"target","c":0,"v":"25"})");assert(sent.size()==n);
 // Collect first, replace in place, then use an individual telegram for every channel.
 assert(shutterPositionTarget(0,"20"));assert(shutterPositionTarget(0,"25"));
 assert(shutterPositionTarget(1,"75"));assert(shutterPositionTarget(2,"0"));assert(shutterPositionTarget(3,"100"));
 assert(state()["queue"].size()==4 && state()["queue"][0][1]==25);
 runFor(199);assert(sent.size()==n);runFor(1500);
 assert(sent.size()==n+4);
 for(uint8_t ch=0;ch<4;++ch){
   const auto &tx=sent[n+ch];
   assert(!tx.group && tx.mask==(1u<<ch) && tx.cmd==(ch%2?CMD_UP:CMD_DOWN));
 }
 assert(state()["moves"].size()==2 && state()["queue"].size()==0);
 begin();assert(state()["notice"]=="busy");
 runFor(45000);assert(!shutterPositionBusy());
 assert(state()["channels"][0][1]==25 && state()["channels"][1][1]==75);
 assert(state()["channels"][2][1]==0 && state()["channels"][3][1]==100);
 // The original regression: a 50% target on channel 4 must never use channel 1's address.
 n=sent.size();assert(shutterPositionTarget(3,"50"));runFor(45000);
 assert(sent.size()==n+3 && sent[n].cmd==CMD_UP && sent[n+1].cmd==CMD_DOWN && sent[n+2].cmd==CMD_STOP);
 for(size_t i=n;i<sent.size();++i)assert(!sent[i].group && sent[i].mask==8);
 assert(state()["channels"][3][1]==50 && !shutterPositionBusy());
 // Each channel uses its own reference timestamp and duration.
 config.position.calibration[0].down[0]=500;config.position.calibration[0].down[1]=1500;config.position.calibration[0].down[2]=2000;
 n=sent.size();assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"25"));runFor(15000);
 assert(sent.size()==n+4 && sent[n].mask==1 && sent[n+1].mask==2 && sent.back().cmd==CMD_STOP && sent.back().mask==1);
 assert(state()["moves"].size()==1 && state()["moves"][0][0]==1 && state()["moves"][0][1]==1);
 shutterPositionManual(0xffff);config.position.calibration[0]=calibration;
 // Sixteen overlapping reference moves, sixteen waiting follow-ups and individual cancellation STOPs.
 for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"25"));
 runFor(5800);assert(state()["moves"].size()==16);
 for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"25"));
 assert(shutterPositionTarget(7,"75"));assert(state()["queue"].size()==16 && state()["queue"][7][1]==75);
 n=sent.size();shutterPositionManual(2);assert(!shutterPositionBusy() && sent.size()==n+16);
 for(uint8_t ch=0;ch<16;++ch)
   assert(!sent[n+ch].group && sent[n+ch].mask==(1u<<ch) && sent[n+ch].cmd==CMD_STOP);
 // A mapped remote cancels only affected moves, clears waiting targets, sends no countercommand.
 assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"75"));runFor(900);
 assert(shutterPositionTarget(2,"50"));n=sent.size();shutterPositionRemote(1,CMD_STOP);
 assert(state()["moves"].size()==1 && state()["moves"][0][0]==1 && state()["queue"].size()==0 && sent.size()==n);
 shutterPositionRemote(2,CMD_UP);assert(!shutterPositionBusy() && sent.size()==n);
 // Direct mode: unknown starts rejected; endpoints estimated from each first frame.
 config.position.reference=false;shutterPositionRemote(0xffff,CMD_STOP);
 assert(!shutterPositionTarget(0,"25"));assert(state()["notice"]=="position_unknown");
 n=sent.size();for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"0"));
 runFor(5800);assert(sent.size()==n+16 && sent.back().mask==0x8000 && !shutterPositionBusy());
 assert(!shutterPositionTarget(0,"25"));runFor(32000);assert(state()["channels"][15][1]==0);
 // Sixteen direct starts are staggered; each receives its own STOP near its deadline.
 n=sent.size();for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"25"));
 runFor(7400);assert(state()["moves"].size()==16);runFor(12000);assert(!shutterPositionBusy());
 unsigned stops=0;
 for(uint8_t ch=0;ch<16;++ch){
   const Tx *up=nullptr,*stop=nullptr;
   for(size_t i=n;i<sent.size();++i)if(sent[i].mask&(uint16_t(1)<<ch)){
     if(sent[i].cmd==CMD_UP)up=&sent[i];if(sent[i].cmd==CMD_STOP)stop=&sent[i];
   }
   assert(up && stop);int32_t error=stop->first-(up->first+calibration.timeTo(25,true));
   assert(error>=-1000 && error<=1000);assert(state()["channels"][ch][1]==25);
 }
 for(size_t i=n;i<sent.size();++i)if(sent[i].cmd==CMD_STOP)++stops;
 assert(stops==16);
 // Short direct runs leave enough radio time to stop each channel.
 // Establish 50% without assuming a measured position; complete the actual controller move first.
 for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"50"));runFor(18000);
 n=sent.size();for(uint8_t ch=0;ch<6;++ch)assert(shutterPositionTarget(ch,"58"));
 runFor(9000);assert(!shutterPositionBusy());
 for(uint8_t ch=0;ch<6;++ch){
   const Tx *up=nullptr,*stop=nullptr;
   for(size_t i=n;i<sent.size();++i)if(sent[i].mask&(uint16_t(1)<<ch)){
     if(sent[i].cmd==CMD_UP)up=&sent[i];if(sent[i].cmd==CMD_STOP)stop=&sent[i];
   }
   assert(up && stop);const auto &c=config.position.calibration[ch];
   int32_t error=stop->first-(up->first+c.timeTo(58,true)-c.timeTo(50,true));
   assert(error>=-1000 && error<=1000);
 }
 // A short newcomer must leave time for the STOP already scheduled.
 // All affected STOPs must still remain within the accepted 1 s timing tolerance.
 shutterPositionCommand(3,CMD_UP);runFor(31000);
 n=sent.size();assert(shutterPositionTarget(0,"90"));clockMs+=200;shutterPositionCyclic();
 clockMs+=1000;assert(shutterPositionTarget(1,"99"));clockMs+=200;shutterPositionCyclic();
 assert(sent.size()==n+1 && state()["queue"].size()==1);runFor(3000);
 assert(!shutterPositionBusy());
 for(uint8_t ch=0;ch<2;++ch){
   const Tx *down=nullptr,*stop=nullptr;
   for(size_t i=n;i<sent.size();++i)if(sent[i].mask&(uint16_t(1)<<ch)){
     if(sent[i].cmd==CMD_DOWN)down=&sent[i];if(sent[i].cmd==CMD_STOP)stop=&sent[i];
   }
   assert(down && stop);int32_t error=stop->first-(down->first+calibration.timeTo(ch==0?90:99,false));
   assert(error>=-1000 && error<=1000);
 }
 // Restore the known 25% starting position for the following same-channel checks.
 shutterPositionCommand(0xffff,CMD_DOWN);runFor(32000);
 for(uint8_t ch=0;ch<16;++ch)assert(shutterPositionTarget(ch,"25"));runFor(18000);
 // Same-channel follow-up starts only after STOP and recalculates from the completed estimate.
 n=sent.size();assert(shutterPositionTarget(0,"50"));runFor(550);assert(shutterPositionTarget(0,"75"));
 runFor(16000);assert(!shutterPositionBusy() && state()["channels"][0][1]==75);
 assert(sent.size()==n+4 && sent[n].cmd==CMD_UP && sent[n+1].cmd==CMD_STOP && sent[n+2].cmd==CMD_UP);
 n=sent.size();assert(shutterPositionTarget(0,"75"));runFor(250);assert(sent.size()==n && !shutterPositionBusy());
 // STOP wins over a new start near its deadline.
 assert(shutterPositionTarget(0,"50"));runFor(550);const uint32_t stopAt=lastTx+calibration.timeTo(50,false)-calibration.timeTo(75,false)-110;
 clockMs=stopAt-400;assert(shutterPositionTarget(1,"50"));runFor(250);n=sent.size();
 shutterPositionCyclic();assert(sent.size()==n);runFor(2000);
 assert(sent[n].cmd==CMD_STOP && sent[n+1].cmd==CMD_UP);shutterPositionManual(0xffff);
 // Very short direct moves cannot block other STOPs; stop immediately after the start returns.
 shutterPositionCommand(1,CMD_DOWN);runFor(32000);
 config.position.calibration[0]={{1,501,2000},{500,1500,2000}};
 n=sent.size();assert(shutterPositionTarget(0,"1"));runFor(1000);
 assert(!shutterPositionBusy() && sent.size()==n+2 && sent.back().cmd==CMD_STOP);
 assert(int32_t(sent.back().first-(sent[n].first+11))<1000);config.position.calibration[0]=calibration;
 // Starts that would align two STOP deadlines wait for a free radio slot.
 shutterPositionCommand(3,CMD_UP);runFor(31000);
 config.position.calibration[0].down[0]=10000;
 config.position.calibration[1].down[0]=9320;
 n=sent.size();assert(shutterPositionTarget(0,"75") && shutterPositionTarget(1,"75"));
 clockMs+=200;shutterPositionCyclic();shutterPositionCyclic();
 assert(sent.size()==n+1 && state()["queue"].size()==1);
 runFor(8000);
 assert(!shutterPositionBusy() && sent.size()==n+4);
 for(uint8_t ch=0;ch<2;++ch){
   assert(sent[n+ch].cmd==CMD_DOWN && sent[n+ch].mask==(1u<<ch));
   assert(sent[n+2+ch].cmd==CMD_STOP && sent[n+2+ch].mask==(1u<<ch));
   const int32_t error=sent[n+2+ch].first-(sent[n+ch].first+config.position.calibration[ch].timeTo(75,false));
   assert(error>=-1000 && error<=1000);
   config.position.calibration[ch]=calibration;
 }
 // Revalidation skips disabled/uncalibrated pending channels.
 config.position.reference=true;assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"25"));
 config.jaro.ch_enable[0]=false;config.position.calibration[1]={};n=sent.size();runFor(250);
 assert(!shutterPositionBusy() && sent.size()==n);config.jaro.ch_enable[0]=true;config.position.calibration[1]=calibration;
 // Failures and global state changes clear every move and queued target.
 for(uint8_t mode=0;mode<3;++mode){
   assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"75"));runFor(900);
   assert(shutterPositionTarget(2,"25"));
   if(mode==0)config.position.enable=false;if(mode==1)setupMode=true;if(mode==2)EspSysUtil::OTA::getInstance().active=true;
   shutterPositionCyclic();assert(!shutterPositionBusy() && sent.back().cmd==CMD_STOP && sent.back().mask==2 && sent[sent.size()-2].mask==1);
   config.position.enable=true;setupMode=false;EspSysUtil::OTA::getInstance().active=false;
 }
 // A failed second reference start sends STOP to the already-started channel.
 assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"75"));
 clockMs+=200;shutterPositionCyclic();radioOK=false;shutterPositionCyclic();radioOK=true;
 assert(!shutterPositionBusy() && state()["notice"]=="send_failed" && sent.back().cmd==CMD_STOP && sent.back().mask==1);
 radioOK=false;target();assert(!shutterPositionBusy() && state()["notice"]=="send_failed");radioOK=true;
 target();runFor(33000);assert(state()["moves"][0][1]==int(PositionMove::Target));
 assert(shutterPositionTarget(0,"75"));radioOK=false;runFor(10000);radioOK=true;
 assert(!shutterPositionBusy() && state()["queue"].size()==0 && state()["channels"][0][1]==-1 && state()["notice"]=="send_failed");
 // Calibration remains exclusive, checks ownership/lease and commits measured values only.
 begin();assert(state()["cal"]["phase"]==1 && !shutterPositionTarget(1,"75"));start();n=sent.size();
 command(R"({"a":"cancel","c":0,"token":8})");assert(shutterPositionBusy() && sent.size()==n);
 runFor(6001);assert(!shutterPositionBusy() && sent.back().cmd==CMD_STOP && state()["notice"]=="timeout");
 begin();start();uint32_t t=lastTx;
 markAt(t+2400);markAt(t+15800);markAt(t+28600);assert(state()["cal"]["phase"]==3);
 start();t=lastTx;markAt(t+12200);markAt(t+26400);markAt(t+29800);assert(state()["cal"]["phase"]==5);
 command(R"({"a":"save","c":0,"token":7})");assert(!shutterPositionBusy() && config.position.calibration[0].up[2]==28600 && state()["notice"]=="saved");
 shutterPositionInvalidate(0);assert(!shutterPositionReady(0));config.position.calibration[0]=calibration;
 // Collection and STOP timing also cross the millis() wrap.
 clockMs=UINT32_MAX-500;config.position.reference=false;shutterPositionCommand(3,CMD_DOWN);runFor(32000);
 clockMs=UINT32_MAX-500;assert(shutterPositionTarget(0,"25"));assert(shutterPositionTarget(1,"25"));runFor(15000);
 assert(!shutterPositionBusy() && state()["channels"][0][1]==25 && state()["channels"][1][1]==25);
 using Motion = ShutterMotion;
 const uint16_t channel5 = 1u << 5;
 size_t from = mqttPositions.size();
 shutterPositionCommand(channel5, CMD_UP);
 assert(state()["channels"][5][1] == -1);
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Opening}}));
 from = mqttPositions.size();
 shutterPositionPublish();
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Opening}}));
 from = mqttPositions.size();
 shutterPositionRemote(channel5, CMD_STOP);
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Still}}));
 config.position.reference = true;
 from = mqttPositions.size();
 assert(shutterPositionTarget(5, "25") && shutterPositionTarget(6, "75"));
 runFor(900);
 assert(state()["channels"][5][1] == -1 && state()["channels"][6][1] == -1);
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Closing}}));
 assert((reports(6, from) == std::vector<Report>{{-1, Motion::Opening}}));
 runFor(45000);
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Closing}, {0, Motion::Still},
                                                {-1, Motion::Opening}, {25, Motion::Still}}));
 assert((reports(6, from) == std::vector<Report>{{-1, Motion::Opening}, {100, Motion::Still},
                                                {-1, Motion::Closing}, {75, Motion::Still}}));
 from = mqttPositions.size();
 assert(shutterPositionTarget(5, "50"));
 radioOK = false;
 runFor(700);
 radioOK = true;
 assert((reports(5, from) == std::vector<Report>{{-1, Motion::Still}}));
 puts("PASS: parallel controller with blocking radio: individual reference/endpoint/STOP telegrams, 16 moves/queued targets, 1 s timing, priority, short moves, wrap, cancellation, calibration and failures");
}

'''
if __name__ == '__main__':
    headers = arduino_json_headers()
    with tempfile.TemporaryDirectory() as directory:
        temp=Path(directory)
        for name, content in HEADERS.items():
            (temp/name).write_text(content)
        (temp/'main.cpp').write_text(MAIN)
        subprocess.run(['c++','-std=c++17','-I'+str(temp),'-I'+str(ROOT/'include'),'-I'+str(headers),str(ROOT/'src/shutterPosition.cpp'),str(temp/'main.cpp'),'-o',str(temp/'test')],check=True)
        subprocess.run([str(temp/'test')],check=True)
