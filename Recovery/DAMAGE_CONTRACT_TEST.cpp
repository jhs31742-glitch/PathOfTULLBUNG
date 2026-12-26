#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>
namespace logger { template<class... T> void info(const char*,T...){} }
namespace RE {
enum class ActorValue{kHealth};
struct Actor{
float health=100;Actor* source=nullptr;float damage=0;bool skip=false,accept=true;int calls=0;unsigned id=1;
Actor* AsActorValueOwner(){return this;} float GetActorValue(ActorValue){return health;}
Actor* GetKiller(){return source;} unsigned GetFormID(){return id;}
bool DoDamage(float n,Actor* s,bool noDifficulty){++calls;source=s;damage=n;skip=noDifficulty;if(accept)health-=n;return accept;}
};
}
int depth=0;bool suppressed=false;
enum class FirewallOrigin{kSecondaryDamage};
struct ScopedTriggerFirewall{ScopedTriggerFirewall(FirewallOrigin){++depth;}~ScopedTriggerFirewall(){--depth;}};
bool IsTriggerSuppressed(){return suppressed||depth>0;}
namespace TULLBUNG::DamageRules{    [[nodiscard]] inline bool
        ApplyResolvedHealthDamage(
            RE::Actor* a_source,
            RE::Actor* a_target,
            float a_resolvedDamage,
            FirewallOrigin a_origin =
                FirewallOrigin::
                    kSecondaryDamage)
    {
        if (!a_target ||
            !std::isfinite(
                a_resolvedDamage) ||
            a_resolvedDamage <= 0.0f ||
            IsTriggerSuppressed()) {

            return false;
        }

        ScopedTriggerFirewall firewall{
            a_origin
        };

        if (!a_source) {
            return false;
        }

        // The amount is already resolved. Keep its value and provide
        // the attacker to the engine without applying difficulty again.
        const bool engineResult = a_target->DoDamage(
            a_resolvedDamage, a_source, true);

        if (auto* values = a_target->AsActorValueOwner();
            values && values->GetActorValue(RE::ActorValue::kHealth) <= 0.0f) {
            auto* killer = a_target->GetKiller();
            logger::info(
                "[POT-DAMAGE-CREDIT] Source={:08X} Target={:08X} Requested={:.3f} EngineResult={} Killer={:08X}",
                a_source->GetFormID(), a_target->GetFormID(),
                a_resolvedDamage, engineResult, killer ? killer->GetFormID() : 0);
        }

        // Preserve the existing caller contract: valid damage was submitted.
        return true;
    }

}
namespace TOAM::Combat
{
    bool ApplyFixedHealthDamage(
        RE::Actor* source,
        RE::Actor* target,
        float damage,
        FirewallOrigin origin) noexcept
    {
        if (!target ||
            !std::isfinite(damage) ||
            damage <= 0.0F ||
            IsTriggerSuppressed()) {
            return false;
        }

        ScopedTriggerFirewall firewall{ origin };

        if (!source) {
            return false;
        }

        // Preserve the resolved amount while letting the engine record
        // the attacker. The final flag skips difficulty adjustment.
        const bool engineResult = target->DoDamage(damage, source, true);

        if (auto* values = target->AsActorValueOwner();
            values && values->GetActorValue(RE::ActorValue::kHealth) <= 0.0F) {
            auto* killer = target->GetKiller();
            logger::info(
                "[TOAM-DAMAGE-CREDIT] Source={:08X} Target={:08X} Requested={:.3f} EngineResult={} Killer={:08X}",
                source->GetFormID(), target->GetFormID(),
                damage, engineResult, killer ? killer->GetFormID() : 0);
        }

        // Preserve the existing caller contract: valid damage was submitted.
        return true;
    }
}

int main(){
auto test=[](auto apply){
RE::Actor src,target;
assert(apply(&src,&target,4.f));assert(target.calls==1&&target.source==&src&&target.damage==4.f&&target.skip&&target.health==96.f&&depth==0);
target.accept=false;assert(apply(&src,&target,10.f));assert(target.calls==2&&target.health==96.f&&depth==0);
assert(!apply(nullptr,&target,4.f));assert(!apply(&src,nullptr,4.f));assert(!apply(&src,&target,0.f));assert(!apply(&src,&target,-1.f));
assert(!apply(&src,&target,std::numeric_limits<float>::quiet_NaN()));assert(!apply(&src,&target,std::numeric_limits<float>::infinity()));assert(target.calls==2&&depth==0);
suppressed=true;assert(!apply(&src,&target,4.f));suppressed=false;assert(target.calls==2&&depth==0);
target.accept=true;target.health=3.f;assert(apply(&src,&target,4.f));assert(target.health==-1.f&&target.source==&src&&depth==0);
};
test([](RE::Actor* s,RE::Actor* t,float n){return TULLBUNG::DamageRules::ApplyResolvedHealthDamage(s,t,n);});
test([](RE::Actor* s,RE::Actor* t,float n){return TOAM::Combat::ApplyFixedHealthDamage(s,t,n,FirewallOrigin::kSecondaryDamage);});
std::cout<<"POT_AND_TOAM_FORWARDING_FIREWALL_INVALID_FAILURE_LETHAL=PASS\n";
}