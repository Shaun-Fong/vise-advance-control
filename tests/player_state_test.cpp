// 0.17.18 player_state pure-logic checks:
// - generic carrying + targeting must not select [phone].
// - a truly held/carried phone prop is a persistent phone-table signal.
// - phone task / camera / legacy phone signals still select [phone].
// - phone mode / loose phone-task result are diagnostics only and never select [phone].
// - vehicle model classification accepts 64-bit model predicates for fighters
//   whose eVehicleClass is MILITARY / a new VI class, while preserving class fallbacks.
#include "player_state.hpp"

#include <cstdio>

namespace {

int g_failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);      \
            ++g_failures;                                                         \
        }                                                                         \
    } while (0)

void test_phone_table_selection() {
    using namespace vise_ps;

    // Regression for the reported false positive: carrying an ordinary object
    // while aiming/targeting is not a phone. It must not select [phone], or the
    // phone table drops LT (Mouse2), the game clears targeting, and the 150ms
    // poll flips back to on_foot forever.
    PlayerState st;
    st.flags = static_cast<std::uint32_t>(kOnFoot | kTargeting | kCarrying);
    CHECK(!st.phone_in_use());
    CHECK(!st.phone_table_active());

    // Only an actual phone prop (model match) holds the phone table while the
    // game's task/camera signals are unavailable. This must not depend on
    // targeting: targeting is produced by the aim binding that the phone table
    // itself replaces, so requiring it would recreate the oscillation.
    st = PlayerState{};
    st.flags = static_cast<std::uint32_t>(kOnFoot | kCarrying);
    st.phone_prop_held = true;
    CHECK(st.phone_in_use());
    CHECK(st.phone_table_active());

    // A held phone is still a phone in a vehicle (phone has top priority).
    st = PlayerState{};
    st.flags = static_cast<std::uint32_t>(kInVehicle | kCarrying);
    st.phone_prop_held = true;
    CHECK(st.phone_table_active());

    // Existing native-phone path must stay independent.
    st = PlayerState{};
    st.phone_state = 9;
    CHECK(st.phone_in_use());
    CHECK(st.phone_table_active());
    st.phone_active = false;
    st.phone_state = 0;
    CHECK(!st.phone_in_use());
    CHECK(!st.phone_table_active());
}

void test_phone_task_native() {
    using namespace vise_ps;
    static_assert(detail::kNIsPedRunningMobilePhoneTask == 0x7D0DA88AD501AD08ull);
    static_assert(detail::kNIsCellCamActiveForPed == 0xE2EB7E2EB1B8BA6Cull);
    static_assert(detail::kNGetMobilePhoneModelForPed == 0xC9C4698B309482AEull);
    static_assert(detail::kNGetCurrentlyHeldEntity == 0x4B9A8E71926063E3ull);
    static_assert(detail::kNGetFirstEntityPedIsCarrying == 0xB0D3D66927F932D5ull);

    PlayerState st;
    st.phone_task_running = true;
    CHECK(st.phone_in_use());
    CHECK(st.phone_table_active());

    // Reproduces the reported unlocked-phone state: 步行 + 搬运 (no targeting), UI signals 0.
    st.flags = static_cast<std::uint32_t>(kOnFoot | kCarrying);
    st.phone_active = false;
    st.phone_state = 0;
    CHECK(st.phone_in_use());
    CHECK(st.phone_table_active());

    // The legacy signals still work on their own.
    st.phone_task_running = false;
    CHECK(!st.phone_in_use());
    st.phone_active = true;
    CHECK(st.phone_in_use());
    st.phone_active = false;
    st.phone_state = 9;
    CHECK(st.phone_in_use());

    // The diagnostic line exposes the new native value.
    st.valid = true;
    st.phone_state = 0;
    st.phone_task_running = true;
    CHECK(st.describe().find("手机任务=1") != std::string::npos);
    st.phone_task_running = false;
    st.flags = 0;
    CHECK(st.describe().find("手机任务=") == std::string::npos);

    // 0.17.17: phone camera keeps the phone table even when the phone task reads 0.
    st = PlayerState{};
    st.phone_cam_active = true;
    CHECK(st.phone_in_use());
    CHECK(st.phone_table_active());
    st.valid = true;
    CHECK(st.describe().find("手机相机=1") != std::string::npos);

    // phone mode and the loose task result are diagnostic-only signals.
    st = PlayerState{};
    st.phone_mode = 2;
    CHECK(!st.phone_in_use());
    st.valid = true;
    CHECK(st.describe().find("手机模式=2") != std::string::npos);
    st = PlayerState{};
    st.phone_task_loose = true;
    CHECK(!st.phone_in_use());
    st.valid = true;
    CHECK(st.describe().find("任务宽松=1") != std::string::npos);
    st.phone_task_loose = false;
    CHECK(st.describe().find("手机任务=") == std::string::npos);
}

void test_phone_prop_model_match() {
    using namespace vise_ps;
    constexpr std::uint64_t kPhoneModel = 0x62F5A2A5D4E0AB13ull;
    constexpr std::uint64_t kOtherModel = 0x1122334455667788ull;

    CHECK(detail::phone_model_matches(kPhoneModel, kPhoneModel));
    CHECK(!detail::phone_model_matches(0u, kPhoneModel));
    CHECK(!detail::phone_model_matches(kPhoneModel, 0u));
    CHECK(!detail::phone_model_matches(kOtherModel, kPhoneModel));

    PlayerState st;
    st.valid = true;
    st.phone_model = kPhoneModel;
    st.held_model = kPhoneModel;
    st.phone_prop_held = true;
    CHECK(st.describe().find("手机道具=1") != std::string::npos);
    CHECK(st.describe().find("手机模型=0x62F5A2A5D4E0AB13") != std::string::npos);
    CHECK(st.describe().find("手持模型=0x62F5A2A5D4E0AB13") != std::string::npos);

    // An ordinary carried object is not a phone, and the diagnostic line still
    // makes the model comparison visible while kCarrying is set.
    st = PlayerState{};
    st.valid = true;
    st.flags = static_cast<std::uint32_t>(kOnFoot | kTargeting | kCarrying);
    st.phone_model = kPhoneModel;
    st.carried_model = kOtherModel;
    st.phone_prop_held = detail::phone_model_matches(st.carried_model, st.phone_model);
    CHECK(!st.phone_prop_held);
    CHECK(!st.phone_table_active());
    CHECK(st.describe().find("手机道具=0") != std::string::npos);
    CHECK(st.describe().find("搬运模型=0x1122334455667788") != std::string::npos);
}

void test_vehicle_classification() {
    using namespace vise_ps;

    static_assert(sizeof(PlayerState::vehicle_model) == 8,
                  "GET_ENTITY_MODEL returns a 64-bit model hash on 1.0.2.1");

    // eVehicleClass values come from the vehicle physics docs, not model types.
    constexpr int kClassMotorcycle = 8;
    constexpr int kClassBicycle = 13;
    constexpr int kClassBoat = 14;
    constexpr int kClassHelicopter = 15;
    constexpr int kClassPlane = 16;
    constexpr int kClassMilitary = 19;
    constexpr int kClassNew24 = 24;

    // The reported bug: fighter jets are not class 15/16. Model predicates fix them.
    CHECK(detail::classify_vehicle_kind(kClassMilitary, true, false) ==
          VehicleKind::Aircraft);
    CHECK(detail::classify_vehicle_kind(kClassNew24, false, true) ==
          VehicleKind::Aircraft);
    CHECK(detail::classify_vehicle_kind(kClassMilitary, false, false) ==
          VehicleKind::Ground);

    // Existing eVehicleClass fallbacks stay intact when a predicate fails / is unavailable.
    CHECK(detail::classify_vehicle_kind(kClassPlane, false, false) ==
          VehicleKind::Aircraft);
    CHECK(detail::classify_vehicle_kind(kClassHelicopter, false, false) ==
          VehicleKind::Aircraft);
    CHECK(detail::classify_vehicle_kind(kClassBoat, false, false) == VehicleKind::Boat);
    CHECK(detail::classify_vehicle_kind(kClassBicycle, false, false) ==
          VehicleKind::Bicycle);
    CHECK(detail::classify_vehicle_kind(kClassMotorcycle, false, false) ==
          VehicleKind::Ground);
    CHECK(detail::classify_vehicle_kind(-1, false, false) == VehicleKind::Unknown);
    CHECK(detail::classify_vehicle_kind(-1, true, false) == VehicleKind::Aircraft);
}

} // namespace

int main() {
    test_phone_table_selection();
    test_phone_task_native();
    test_phone_prop_model_match();
    test_vehicle_classification();
    if (g_failures == 0) {
        std::printf("ALL PASS (0 failure(s))\n");
        return 0;
    }
    std::printf("FAILED (%d failure(s))\n", g_failures);
    return 1;
}
