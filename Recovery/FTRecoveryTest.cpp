
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <cassert>
#include <iostream>
#include "Profiles/BoundedJson.h"
using Json=POT::Precode::Json;using PrismaView=std::uint64_t;using HWND=void*;
using StatusSink=void(*)(const char*);
namespace logger {template<class...T>void info(T&&...){} }
struct MockApi{bool hidden=true;unsigned shows=0;std::vector<std::string> packets;
 bool IsValid(PrismaView v){return v==1;}void Hide(PrismaView){hidden=true;}
 void Show(PrismaView){hidden=false;++shows;}
 void InteropCall(PrismaView,const char*,const char* p){packets.emplace_back(p);}} mock;
namespace PRISMA_UI_API{using IVPrismaUI1=MockApi;}
std::vector<std::function<void()>> queue;
void OwnerTask(std::function<void()> f){queue.push_back(f);}
void drain(){auto work=std::move(queue);queue.clear();for(auto& f:work)f();}
namespace REL{
 struct Version{unsigned a,b,c,d;constexpr bool operator==(const Version&)const=default;};
 struct Module{Version v{1,5,97,0};static Module& get(){static Module m;return m;}Version version(){return v;}};
}
constexpr std::uint64_t kMaxSerial=9007199254740991ULL;
constexpr char kViewPath[]="pathoftullbung_debug/floating_title/index.html";
struct State {
    std::recursive_mutex mutex;
    std::atomic<bool> dirty{true};
    std::atomic<unsigned> callbacks{0};
    PRISMA_UI_API::IVPrismaUI1* api{};
    StatusSink status{};
    PrismaView view{};
    bool attempted{},dom{},rendererReady{},ready{},enabled{},styleReady{},pending{true},inflight{},suspended{};
    std::uint64_t session{1},revision{1},styleRevision{},serial{},lastEngineFrame{};
    std::uint64_t flightSession{},flightRevision{},flightSerial{};
    bool flightIsFrame{},flightVisible{};
    std::uint32_t frameThread{};
    HWND timerWindow{};
    bool frameThreadRejected{}, restorePending{};
    unsigned frameDiagnostics{},viewportDiagnostics{};
    std::chrono::steady_clock::time_point sentAt{};
    std::array<bool,6> active{};
    std::array<std::string,6> text{};
    std::string pendingOn;
    std::chrono::steady_clock::time_point pendingOnUntil{};
    std::string style{"null"},fonts{R"({"fonts":[]})"};
    const char* reason{"off"};
};
// Intentional process lifetime: callbacks/tasks never capture a destructible owner.
// No FreeLibrary/hot unload, engine cleanup in static destructors or dynamic rebind.
State& S(){static auto* value=new State;return *value;}
std::string Q(std::string_view value){
    std::string out="\"";
    for(unsigned char ch:value){switch(ch){
    case '\\':out+="\\\\";break;case '"':out+="\\\"";break;
    case '\n':out+="\\n";break;case '\r':out+="\\r";break;case '\t':out+="\\t";break;
    default:if(ch<32){constexpr char hex[]="0123456789abcdef";out+="\\u00";out+=hex[ch>>4];out+=hex[ch&15];}else out+=static_cast<char>(ch);
    }}return out+'"';
}
void Require(bool ok){if(!ok)throw std::runtime_error("ft-packet-invalid");}
std::uint64_t U(const Json& value){
    Require(value.type==Json::Number&&value.n>=0&&value.n<=static_cast<double>(kMaxSerial)&&std::floor(value.n)==value.n);
    return static_cast<std::uint64_t>(value.n);
}
double N(const Json& value,double low,double high){
    Require(value.type==Json::Number&&std::isfinite(value.n)&&std::floor(value.n)==value.n&&value.n>=low&&value.n<=high);return value.n;
}
bool Color(const Json& v){
    if(v.type!=Json::String||v.s.size()!=7||v.s[0]!='#')return false;
    for(std::size_t i=1;i<7;++i)if(!((v.s[i]>='0'&&v.s[i]<='9')||(v.s[i]>='a'&&v.s[i]<='f')||(v.s[i]>='A'&&v.s[i]<='F')))return false;
    return true;
}
void Hide(State& s){if(s.api&&s.view&&s.api->IsValid(s.view))s.api->Hide(s.view);}
void Status(State& s,std::uint64_t request=0,const char* result=nullptr){
    if(!s.status)return;
    const auto payload=std::string(R"({"kind":"ft-status","session":)")+std::to_string(s.session)+
        R"(,"enabled":)"+(s.enabled?"true":"false")+R"(,"driverBound":)"+(s.frameThread?"true":"false")+
        R"(,"reason":)"+Q(result?result:s.reason)+
        (request?R"(,"request":)"+std::to_string(request):std::string{})+"}";
    s.status(payload.c_str());
}
void Stop(State& s,const char* reason){
    s.pendingOn.clear();
    s.enabled=false;s.reason=reason;s.pending=true;Hide(s);
}
bool Advance(State& s,std::uint64_t& n){
    if(n==kMaxSerial){Stop(s,"serial-limit");return false;}++n;return true;
}
void FlushState(State& s){
    if(!s.ready||s.restorePending||!s.api||!s.view||!s.dom||!s.rendererReady||!s.pending||s.inflight||!s.api->IsValid(s.view))return;
    std::string payload=R"({"kind":"state","session":)"+std::to_string(s.session)+R"(,"revision":)"+std::to_string(s.revision)+
        R"(,"enabled":)"+(s.ready&&s.enabled&&s.styleReady?"true":"false")+R"(,"style":)"+s.style+R"(,"catalog":)"+s.fonts+R"(,"blocks":[)";
    for(std::size_t i=0;i<6;++i){if(i)payload+=',';payload+=R"({"slot":)"+std::to_string(i+1)+
        R"(,"active":)"+(s.active[i]?"true":"false")+R"(,"text":)"+Q(s.text[i])+"}";}
    payload+="]}";
    // Exactly one state OR frame is outstanding, with one latest pending state.
    s.inflight=true;s.flightIsFrame=false;s.flightSession=s.session;s.flightRevision=s.revision;s.flightSerial=0;
    s.sentAt=std::chrono::steady_clock::now();s.pending=false;
    s.api->InteropCall(s.view,"tullFTReceive",payload.c_str());
}
void Changed(State& s,std::uint64_t request=0){
    Hide(s);s.pending=true;Advance(s,s.revision);FlushState(s);Status(s,request);
}
void RecoverTransport(State& s){
    // Preserve user ON; a delayed renderer is not an explicit OFF request.
    Hide(s);
    s.inflight=false;
    s.flightVisible=false;
    s.suspended=true;
    s.reason="transport-recovering";
    s.pending=true;
    if(!Advance(s,s.revision))return;
    // Invalidate delayed ACK/font results before resending current state.
    FlushState(s);
    Status(s);
}
void Receipt(const char* argument) noexcept {
    try{
        if(!argument)return;
        const auto length=strnlen_s(argument,257);if(length>256)return;
        std::string owned(argument,length); // Prisma pointer never outlives this call.
        OwnerTask([owned=std::move(owned)](){
            auto& s=S();const auto j=POT::Precode::ParseJson(owned);
            const auto& kind=j.at("kind");Require(kind.type==Json::String);
            if(kind.s=="ready"){
                if(j.o.size()==1&&s.view&&s.api&&s.api->IsValid(s.view)&&!s.rendererReady){
                    s.rendererReady=true;
                    FlushState(s);
                }
                return;
            }
            const auto session=U(j.at("session")),revision=U(j.at("revision"));
            if(kind.s=="font-failed"){
                if(session==s.session&&revision==s.revision){Stop(s,"font-failed");Status(s);}return;
            }
            const bool frame=kind.s=="frame";Require(frame||kind.s=="state");
            const auto serial=frame?U(j.at("serial")):0;
            if(!s.inflight||session!=s.flightSession||revision!=s.flightRevision||
                frame!=s.flightIsFrame||serial!=s.flightSerial)return;
            // A superseded receipt releases transport capacity only, never display permission.
            s.inflight=false;
            if(session==s.session&&revision==s.revision&&std::string_view(s.reason)=="transport-recovering"){
                s.reason="awaiting-frame";
                logger::info("[FTMIN] Renderer transport recovered | Session={}",s.session);
                Status(s);
            }
            if(frame&&s.flightVisible&&!s.suspended&&!s.frameThreadRejected&&session==s.session&&revision==s.revision&&s.ready&&s.enabled&&s.styleReady&&s.api&&s.api->IsValid(s.view))
                s.api->Show(s.view);
            FlushState(s);
        });
    }catch(...){}
}
bool FrameRuntimeSupported() {
    const auto v=REL::Module::get().version();
    constexpr std::array supported{
        REL::Version{1,5,97,0}, REL::Version{1,6,318,0}, REL::Version{1,6,323,0},
        REL::Version{1,6,342,0}, REL::Version{1,6,353,0}, REL::Version{1,6,629,0},
        REL::Version{1,6,640,0}, REL::Version{1,6,659,0}, REL::Version{1,6,1130,0},
        REL::Version{1,6,1170,0}, REL::Version{1,6,1179,0}
    };
    for(const auto version:supported)if(v==version)return true;
    return false;
}

int main(){
 for(unsigned n: {318u,323u,342u,353u,629u,640u,659u,1130u,1170u,1179u}){
 REL::Module::get().v={1,6,n,0};assert(FrameRuntimeSupported());}
 REL::Module::get().v={1,5,97,0};assert(FrameRuntimeSupported());
 for(auto v:std::array{REL::Version{1,6,999,0},REL::Version{1,7,0,0},REL::Version{1,4,15,0}}){REL::Module::get().v=v;assert(!FrameRuntimeSupported());}
 auto& s=S();s.api=&mock;s.view=1;s.ready=s.dom=s.rendererReady=s.styleReady=s.enabled=true;
 s.style="{}";s.session=3;s.revision=9;s.inflight=true;s.flightSession=3;s.flightRevision=9;s.flightIsFrame=true;s.flightSerial=5;s.flightVisible=true;
 RecoverTransport(s);assert(s.enabled&&s.revision==10&&s.inflight&&!s.flightVisible&&s.suspended&&mock.hidden);
 assert(mock.packets.size()==1&&POT::Precode::ParseJson(mock.packets.back()).at("enabled").b);
 Receipt(R"({"kind":"frame","session":3,"revision":9,"serial":5})");drain();assert(s.inflight&&mock.shows==0);
 Receipt(R"({"kind":"font-failed","session":3,"revision":9})");drain();assert(s.enabled);
 Receipt(R"({"kind":"state","session":3,"revision":10})");drain();assert(!s.inflight&&s.enabled&&std::string_view(s.reason)=="awaiting-frame");
 s.inflight=true;s.flightIsFrame=true;s.flightVisible=true;s.flightSession=3;s.flightRevision=10;s.flightSerial=17;s.suspended=false;
 Receipt(R"({"kind":"frame","session":3,"revision":10,"serial":17})");drain();assert(mock.shows==1&&!mock.hidden);
 Receipt(R"({"kind":"frame","session":3,"revision":10,"serial":17})");drain();assert(mock.shows==1);
 // Repeated outage retains ON and advances ownership; no preference-file writes exist in recovery.
 RecoverTransport(s);auto current=s.revision;RecoverTransport(s);assert(s.enabled&&s.revision==current+1&&mock.hidden);
 auto before=mock.shows;Stop(s,"off");s.inflight=true;s.flightIsFrame=true;s.flightSession=3;s.flightRevision=s.revision;s.flightSerial=18;s.flightVisible=true;s.suspended=false;
 auto ack=std::string("{\"kind\":\"frame\",\"session\":3,\"revision\":")+std::to_string(s.revision)+",\"serial\":18}";
 Receipt(ack.c_str());drain();assert(!s.enabled&&mock.shows==before&&mock.hidden);
 s.enabled=true;s.session=4;Receipt(ack.c_str());drain();assert(mock.shows==before);
 s.revision=kMaxSerial;RecoverTransport(s);assert(!s.enabled);
 std::cout<<"PASS actual FT source: SE/AE matrix, unsupported runtime rejection, ON retention, revision replay protection, stale font/ACK, recovery ACK, current-frame show, duplicate ACK, explicit OFF, session isolation, serial overflow\n";
}
