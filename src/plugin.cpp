#include <vise.hpp>
#include "garages_generated.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <span>

namespace {

// Vanilla donor hashes (Atlantic Court + Multi-slot donor containers)
constexpr uint32_t kDonorPropHash     = 0x25797657u;
constexpr uint32_t kDonorIn1Hash      = 0x29A5F3A0u;
constexpr uint32_t kDonorIn2Hash      = 0x39A4CA32u;
constexpr uint32_t kDonorInnerLegacy  = 0x204CFC5Au;
constexpr uint32_t kDonorReaHash      = 0xB1D2DF11u;
constexpr uint32_t kPausemapGoalCtx   = 342560142u;

// Luau -> C++ multi-garage sync protocol (via MAP::_BLIP_SET_TEXT_BY_HASH)
//   blip_id = -28100 - idx, arg1 = 0|1       -> owned state for garage[idx]
//   blip_id = -28200 - idx, arg1 = mask      -> zone mask for garage[idx]
//   blip_id = -28300 - idx, arg1 = 0         -> clear blip_id for garage[idx]
//   blip_id = -28002,       arg1 = charHash  -> player character hash
//   blip_id = -28004,       arg1 = locHash   -> silent discovery target
constexpr int32_t  kSigOwnedBase      = -28100;
constexpr int32_t  kSigZoneBase       = -28200;
constexpr int32_t  kSigClearBase      = -28300;
constexpr int32_t  kSigBlipCharHash   = -28002;
constexpr int32_t  kSigSilentDisc     = -28004;

// Legacy v1.0.2 single-garage signal aliases (routed to garage[0])
constexpr uint32_t kLegacyOwnedFalse  = 0xB1D2DF1Du;
constexpr uint32_t kLegacyOwnedTrue   = 0xB1D2DF1Eu;
constexpr int32_t  kLegacyZoneMask    = -28001;
constexpr int32_t  kLegacyBlipClear   = -28003;

// Real-estate zone tags & event ID
constexpr int32_t  kEventEstateZone   = 1810711807;
constexpr int32_t  kEventEstateGroup  = 0;
constexpr uint32_t kTagExtended       = static_cast<uint32_t>(-511675617);   // joaat("extended")
constexpr uint32_t kTagProperty       = static_cast<uint32_t>(-1480791665);  // property zone
constexpr uint32_t kTagInterior       = static_cast<uint32_t>(560567274);    // joaat("INTERIOR")
constexpr uint32_t kTagGarageIn       = static_cast<uint32_t>(-427779718);   // garage entry
constexpr uint32_t kTagGarageVeh      = static_cast<uint32_t>(-972779169);   // 0xC604915F -> T12555 unpark

// Core unlock / realestate / inventory RVAs (Build 1.0.2.1)
constexpr uint64_t kRvaUnlockFlagSet         = 0x020F4290ULL;
constexpr uint64_t kRvaIsUnlocked            = 0x01500390ULL;
constexpr uint64_t kRvaIsVisible             = 0x044D2510ULL;
constexpr uint64_t kRvaInvUnlockCheck        = 0x02EC3CA0ULL;

constexpr uint64_t kRvaIsDiscovered          = 0x0040F010ULL;
constexpr uint64_t kRvaSetDiscovered         = 0x00410BE0ULL;
constexpr uint64_t kRvaWrapAnchorCoords      = 0x03CD1840ULL;
constexpr uint64_t kRvaWrapActivateGoalCtx   = 0x03C04220ULL;
constexpr uint64_t kRvaInnerSetPausemap      = 0x044EDC60ULL;
constexpr uint64_t kRvaWrapAssignedSlot      = 0x03CD0AB0ULL;
constexpr uint64_t kRvaWrapBlipSetText       = 0x044BC690ULL;
constexpr uint64_t kRvaWrapOwnedItems        = 0x0445E730ULL;
constexpr uint64_t kRvaEnumOwnedEstates      = 0x015B2B10ULL;

constexpr uint64_t kRvaValidateItemList      = 0x03EA0790ULL;
constexpr uint64_t kRvaCommitItems           = 0x03EADBD0ULL;

constexpr uint64_t kRvaWrapCurOwnedEstates   = 0x0445DCA0ULL;
constexpr uint64_t kRvaWrapCurOwnedForChar   = 0x0445DC50ULL;
constexpr uint64_t kRvaWrapOwnerChars        = 0x0445DF70ULL;
constexpr uint64_t kRvaEstateCb              = 0x04483AC0ULL;

constexpr uint64_t kRvaWrapAreaFromHash      = 0x03C19880ULL;
constexpr uint64_t kRvaWrapAreaPos           = 0x03C19A50ULL;
constexpr uint64_t kRvaWrapPointInArea       = 0x03C19FE0ULL;
constexpr uint64_t kRvaWrapDequeueEvents     = 0x029CC290ULL;
constexpr uint64_t kRvaWrapGetEventData      = 0x029CC370ULL;

constexpr uint64_t kRvaWrapFindBlipLoc       = 0x03CD0560ULL;
constexpr uint64_t kRvaWrapFindBlipLocIdx    = 0x03CD0510ULL;
constexpr uint64_t kRvaWrapGetBlipNameSlot   = 0x03CD0B10ULL;
constexpr uint64_t kRvaWrapGetOrCreateBlip   = 0x03E86B30ULL;
constexpr uint64_t kRvaWrapTryGetLocDisp     = 0x04509C50ULL;
constexpr uint64_t kRvaWrapTryGetZoneDisp    = 0x0450A250ULL;
constexpr uint64_t kRvaWrapTryGetLocCat      = 0x04509BF0ULL;
constexpr uint64_t kRvaWrapTryGetZoneCat     = 0x0450A1F0ULL;
constexpr uint64_t kRvaWrapGetSpecialType    = 0x03CD3380ULL;
constexpr uint64_t kRvaWrapIsOfLocType       = 0x03CD45C0ULL;
constexpr uint64_t kRvaWrapGetHashLocType    = 0x03CD2080ULL;
constexpr uint64_t kRvaWrapGetStateFlags     = 0x03CD33E0ULL;
constexpr uint64_t kRvaWrapSetStateFlag      = 0x03CD8A00ULL;
constexpr uint64_t kRvaWrapClearStateFlag    = 0x03CCE580ULL;
constexpr uint64_t kRvaWrapIsStateFlagSet    = 0x03CD4AC0ULL;
constexpr uint64_t kRvaWrapGetLotIndexEstate = 0x0445E2F0ULL;

constexpr uint64_t kRvaWrapTryGetLocEntries  = 0x03E92BA0ULL;
constexpr uint64_t kRvaWrapTryGetLocEntryCnt = 0x03E92C10ULL;
constexpr uint64_t kRvaWrapGetGroupMembers   = 0x03E85960ULL;
constexpr uint64_t kRvaWrapTryGetLocCoords   = 0x03E92B40ULL;
constexpr uint64_t kRvaWrapTryGetLocName     = 0x03E92CD0ULL;

constexpr uint64_t kRvaWrapBlipSetStyle      = 0x044BC630ULL;
constexpr uint64_t kRvaWrapSetBlipSprite     = 0x044C29C0ULL;
constexpr uint64_t kRvaWrapAttachBlipLoc     = 0x044FCB50ULL;
constexpr uint64_t kRvaWrapBlipAddCoords     = 0x044BBFE0ULL;
constexpr uint32_t kStyleParkingSlot         = 0x9202E88Eu;
constexpr int32_t  kSigAllowParkingBlip      = -28400;

constexpr uint32_t kCatGaragesMain           = 0xC2AEC813u; // Owned garages
constexpr uint32_t kCatGaragesAlt            = 0xD5DA9DC6u; // All garages (owned + for-sale)
constexpr uint32_t kSpriteGarage             = 0x79B23F08u;
constexpr uint32_t kStyleForSale             = 0xE87FC040u;
constexpr uint32_t kStyleOwnedBase           = 0xFA79D23Fu;
constexpr uint32_t kStyleOwnedGarage         = 0x493FE1FEu;
constexpr uint32_t kStyleOwnedAlt            = 0x138641C4u;

constexpr std::array<uint8_t, 16> kExpFlagSet              = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D,0xF3,0xEC,0x82,0x08,0x89,0xCE,0x89 };
constexpr std::array<uint8_t, 16> kExpUnlocked             = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D,0xF3,0x2B,0x42,0x09,0x89,0xCE,0x89 };
constexpr std::array<uint8_t, 16> kExpVisible              = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D,0x73,0x0A,0x45,0x06,0x89,0xCE,0x89 };
constexpr std::array<uint8_t, 16> kExpInvUnlockCheck       = { 0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x98,0x00,0x00,0x00,0x4C,0x8B,0x35,0xDD };
constexpr std::array<uint8_t, 16> kExpIsDiscovered         = { 0x56,0x85,0xC9,0x0F,0x84,0xAE,0x00,0x00,0x00,0x44,0x8B,0x05,0x50,0x60,0xA1,0x09 };
constexpr std::array<uint8_t, 16> kExpSetDiscovered        = { 0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x30,0x8B,0x35,0x80,0x44,0xA1,0x09 };
constexpr std::array<uint8_t, 16> kExpWrapAnchorCoords     = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3C };
constexpr std::array<uint8_t, 16> kExpWrapActivateGoalCtx  = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x43 };
constexpr std::array<uint8_t, 16> kExpInnerSetPausemap     = { 0x56,0x53,0x48,0x83,0xEC,0x48,0xC5,0xF8,0x29,0x74,0x24,0x30,0x44,0x89,0xC3,0xC5 };
constexpr std::array<uint8_t, 16> kExpWrapAssignedSlot     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x33,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapBlipSetText      = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2A,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapOwnedItems       = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpEnumOwnedEstates     = { 0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x68 };
constexpr std::array<uint8_t, 16> kExpValidateItemList     = { 0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0xB8,0x48,0x12,0x00 };
constexpr std::array<uint8_t, 16> kExpCommitItems          = { 0x56,0x57,0x53,0x48,0x81,0xEC,0x00,0x02,0x00,0x00,0x48,0x89,0xD6,0x89,0xCA,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapCurOwnedEstates  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x29,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapCurOwnedForChar  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapOwnerChars       = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpEstateCb             = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0x31,0x48,0x89,0xD7,0x48,0x8B,0x1E };
constexpr std::array<uint8_t, 16> kExpWrapBlipAddCoords    = { 0x56,0x57,0x48,0x83,0xEC,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapAreaFromHash     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x30,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapAreaPos          = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3E };
constexpr std::array<uint8_t, 16> kExpWrapPointInArea      = { 0x56,0x57,0x48,0x83,0xEC,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x41,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapDequeueEvents    = { 0x56,0x57,0x48,0x83,0xEC,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x44,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetEventData     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3B,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapFindBlipLoc      = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x43 };
constexpr std::array<uint8_t, 16> kExpWrapFindBlipLocIdx   = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetBlipNameSlot  = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x47 };
constexpr std::array<uint8_t, 16> kExpWrapGetOrCreateBlip  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x30,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocDisp    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x38,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetZoneDisp   = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x38,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocCat     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetZoneCat    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetSpecialType   = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x30,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapIsOfLocType      = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x34,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetHashLocType   = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x43 };
constexpr std::array<uint8_t, 16> kExpWrapGetStateFlags    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x30,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapSetStateFlag     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2A,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapClearStateFlag   = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2A,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapIsStateFlagSet   = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x34,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetLotIndexEstate= { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocEntries = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x40 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocEntryCnt= { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetGroupMembers  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocCoords  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocName    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapBlipSetStyle     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x34,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapSetBlipSprite    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x32,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapAttachBlipLoc    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2A,0x48 };

struct LocEntriesSpan {
    const uint8_t* ptr;
    uint32_t       count;
    uint32_t       elem_sz;
};

struct ScrNativeCtx {
    uint64_t* args;
    void*     ret;
    int32_t   arg_count;
};

struct PendingZoneEv {
    uint64_t seq;
    uint32_t rea_hash;
    uint32_t tag;
    uint32_t entered;
    int64_t  enqueued_ms;
    bool     delivered;
    uint32_t proj_count;
};

struct ActiveZoneEv {
    int32_t  idx;
    uint64_t seq;
    uint32_t rea_hash;
    uint32_t tag;
    uint32_t entered;
    uint32_t proj_count;
    bool     logged;
};

struct GarageRuntime {
    std::atomic<int32_t>  blip_id{0};
    std::atomic<bool>     owned{false};
    std::atomic<uint32_t> zone_mask{0};
    std::atomic<uint32_t> state_flags{0};
    std::atomic<int32_t>  free_spots{-1}; // 0xFF = full (0 free), 1..slot_count = free spots
};

struct EstateEnumCallback {
    void* ctx;
    void* fn;
    void* meta1;
    void* meta2;
};

using UnlockFn           = uint8_t(uint32_t, uint32_t);
using InvUnlockCheckFn   = uint8_t(uint32_t, const uint8_t*, void*);
using IsDiscoveredFn     = uint8_t(uint32_t);
using SetDiscoveredFn    = uint8_t(uint32_t, uint8_t, uint32_t, uint8_t, uint8_t);
using ScrNativeWrapFn    = void(ScrNativeCtx*);
using InnerSetPausemapFn = void(const float*, float, uint8_t);
using ValidateItemListFn = int32_t(int32_t, uintptr_t);
using CommitItemsFn      = int32_t(int32_t, const uint64_t*);
using EstateCbFn         = uint8_t(void*, const void*);
using EnumOwnedEstatesFn = void(const uint32_t*, uint32_t, uint8_t, EstateEnumCallback*);

vise::Host session(nullptr);

UnlockFn*           orig_flag_set            = nullptr;
UnlockFn*           orig_unlocked            = nullptr;
UnlockFn*           orig_visible             = nullptr;
InvUnlockCheckFn*   orig_inv_unlock_check    = nullptr;
IsDiscoveredFn*     orig_is_discovered       = nullptr;
SetDiscoveredFn*    orig_set_discovered      = nullptr;
ScrNativeWrapFn*    orig_anchor_wrap         = nullptr;
ScrNativeWrapFn*    orig_goal_ctx_wrap       = nullptr;
InnerSetPausemapFn* orig_inner_pausemap      = nullptr;
ScrNativeWrapFn*    orig_assigned_slot       = nullptr;
ScrNativeWrapFn*    orig_blip_set_text       = nullptr;
ScrNativeWrapFn*    orig_owned_items         = nullptr;
EnumOwnedEstatesFn* orig_enum_owned_estates  = nullptr;
ValidateItemListFn* orig_validate_list       = nullptr;
CommitItemsFn*      orig_commit_items        = nullptr;
ScrNativeWrapFn*    orig_cur_estates         = nullptr;
ScrNativeWrapFn*    orig_cur_estates_char    = nullptr;
ScrNativeWrapFn*    orig_owner_chars         = nullptr;
EstateCbFn*         orig_estate_cb           = nullptr;
ScrNativeWrapFn*    orig_area_from_hash      = nullptr;
ScrNativeWrapFn*    orig_area_pos            = nullptr;
ScrNativeWrapFn*    orig_point_in_area       = nullptr;
ScrNativeWrapFn*    orig_dequeue_events      = nullptr;
ScrNativeWrapFn*    orig_get_event_data      = nullptr;
ScrNativeWrapFn*    orig_find_blip_loc       = nullptr;
ScrNativeWrapFn*    orig_find_blip_loc_idx   = nullptr;
ScrNativeWrapFn*    orig_get_blip_name_slot  = nullptr;
ScrNativeWrapFn*    orig_get_or_create_blip  = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_disp    = nullptr;
ScrNativeWrapFn*    orig_try_get_zone_disp   = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_cat     = nullptr;
ScrNativeWrapFn*    orig_try_get_zone_cat    = nullptr;
ScrNativeWrapFn*    orig_get_special_type    = nullptr;
ScrNativeWrapFn*    orig_is_of_loc_type      = nullptr;
ScrNativeWrapFn*    orig_get_hash_loc_type   = nullptr;
ScrNativeWrapFn*    orig_get_state_flags     = nullptr;
ScrNativeWrapFn*    orig_set_state_flag      = nullptr;
ScrNativeWrapFn*    orig_clear_state_flag    = nullptr;
ScrNativeWrapFn*    orig_is_state_flag_set   = nullptr;
ScrNativeWrapFn*    orig_get_lot_index       = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_entries = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_cnt     = nullptr;
ScrNativeWrapFn*    orig_get_group_members   = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_coords  = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_name    = nullptr;
ScrNativeWrapFn*    orig_blip_set_style      = nullptr;
ScrNativeWrapFn*    orig_set_blip_sprite     = nullptr;
ScrNativeWrapFn*    orig_attach_blip_loc     = nullptr;
ScrNativeWrapFn*    orig_blip_add_coords     = nullptr;

vise_handle_t h_flag_set{}, h_unlocked{}, h_visible{}, h_inv_unl{};
vise_handle_t h_is_disc{}, h_set_disc{}, h_anchor{}, h_goal_ctx{}, h_inner_pm{};
vise_handle_t h_assigned_slot{}, h_blip_text{}, h_owned_items{}, h_enum_owned_estates{};
vise_handle_t h_validate{}, h_commit{};
vise_handle_t h_cur_estates{}, h_cur_estates_char{}, h_owner_chars{}, h_estate_cb{};
vise_handle_t h_area_from_hash{}, h_area_pos{}, h_point_in_area{};
vise_handle_t h_dequeue_events{}, h_get_event_data{};
vise_handle_t h_find_blip_loc{}, h_find_blip_loc_idx{}, h_get_blip_name_slot{}, h_get_or_create_blip{};
vise_handle_t h_try_get_loc_disp{}, h_try_get_zone_disp{}, h_try_get_loc_cat{}, h_try_get_zone_cat{};
vise_handle_t h_get_special_type{}, h_is_of_loc_type{}, h_get_hash_loc_type{};
vise_handle_t h_get_state_flags{}, h_set_state_flag{}, h_clear_state_flag{}, h_is_state_flag_set{}, h_get_lot_index{};
vise_handle_t h_try_get_loc_entries{}, h_try_get_loc_cnt{}, h_get_group_members{}, h_try_get_loc_coords{}, h_try_get_loc_name{};
vise_handle_t h_blip_set_style{}, h_set_blip_sprite{}, h_attach_blip_loc{}, h_blip_add_coords{};

bool has_flag_set = false, has_unlocked = false, has_visible = false, has_inv_unl = false;
bool has_is_disc = false, has_set_disc = false, has_anchor = false, has_goal_ctx = false, has_inner_pm = false;
bool has_assigned_slot = false, has_blip_text = false, has_owned_items = false, has_enum_owned_estates = false;
bool has_validate = false, has_commit = false;
bool has_cur_estates = false, has_cur_estates_char = false, has_owner_chars = false, has_estate_cb = false;
bool has_area_from_hash = false, has_area_pos = false, has_point_in_area = false;
bool has_dequeue_events = false, has_get_event_data = false;
bool has_find_blip_loc = false, has_find_blip_loc_idx = false, has_get_blip_name_slot = false, has_get_or_create_blip = false;
bool has_try_get_loc_disp = false, has_try_get_zone_disp = false, has_try_get_loc_cat = false, has_try_get_zone_cat = false;
bool has_get_special_type = false, has_is_of_loc_type = false, has_get_hash_loc_type = false;
bool has_get_state_flags = false, has_set_state_flag = false, has_clear_state_flag = false, has_is_state_flag_set = false, has_get_lot_index = false;
bool has_try_get_loc_entries = false, has_try_get_loc_cnt = false, has_get_group_members = false, has_try_get_loc_coords = false, has_try_get_loc_name = false;
bool has_blip_set_style = false, has_set_blip_sprite = false, has_attach_blip_loc = false, has_blip_add_coords = false;

// Per-garage runtime state
std::array<GarageRuntime, leonida::kGarageCount> g_rt{};

// Legend dynamic ring buffer (supports up to 256 total entries)
constexpr size_t kLegendRingSize   = 4;
constexpr size_t kLegendMaxEntries = 256;
alignas(16) uint8_t g_legend_bufs[kLegendRingSize][kLegendMaxEntries * 32] = {};
std::atomic<uint32_t> g_legend_ring{0};
std::array<std::atomic<uint32_t>, 4> g_garage_legend_cats{};

std::atomic<int64_t>  g_last_pausemap_ms{0};
std::atomic<int64_t>  g_last_touched_ms{0};
std::atomic<int32_t>  g_last_touched_garage{-1};
std::atomic<uint32_t> g_player_char_hash{0};
std::atomic<uint32_t> g_sample_owned_estate{0};
std::atomic<uint32_t> g_silent_disc_target{0};
std::atomic<bool>     g_allow_parking_blip{false};

std::mutex g_ev_mtx;
std::array<PendingZoneEv, 128> g_ev_queue{};
size_t   g_ev_head = 0, g_ev_tail = 0, g_ev_count = 0;
uint64_t g_ev_next_seq = 1;
uint64_t g_loop_proj_seq = 0;

constexpr size_t kMaxActiveBatch = 32;
std::array<ActiveZoneEv, kMaxActiveBatch> g_active_batch{};
size_t g_active_ev_count = 0;

std::atomic<int> cnt_disc_log{0}, cnt_goal_log{0};
std::atomic<int> cnt_cur_est_log{0}, cnt_owner_char_log{0};
std::atomic<int> cnt_area_log{0}, cnt_ev_log{0}, cnt_ev_proj_log{0};
std::atomic<int> cnt_find_blip_log{0}, cnt_disp_log{0}, cnt_lot_log{0};
std::atomic<int> cnt_entries_log{0}, cnt_grp_log{0}, cnt_blip_guard_log{0}, cnt_enum_log{0}, cnt_park_blip_log{0};

int64_t now_ms() noexcept {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void log_info(const char* msg) noexcept {
    if (session) session.log(VISE_LOG_INFO, msg);
}

// ---------------------------------------------------------------------------
// Multi-Garage Lookup Helpers
// ---------------------------------------------------------------------------
inline int find_by_rea(uint32_t rea_hash) noexcept {
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        if (leonida::kGarages[i].rea_hash == rea_hash) return static_cast<int>(i);
    }
    return -1;
}

inline int find_by_blip(int32_t blip_id) noexcept {
    if (blip_id <= 0) return -1;
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        if (g_rt[i].blip_id.load(std::memory_order_relaxed) == blip_id) return static_cast<int>(i);
    }
    return -1;
}

inline bool find_slot_by_vol(uint32_t vol_hash, int& out_g, int& out_slot) noexcept {
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        const auto& g = leonida::kGarages[i];
        if (vol_hash >= g.slot_vol_base && vol_hash < g.slot_vol_base + static_cast<uint32_t>(g.slot_count)) {
            out_g    = static_cast<int>(i);
            out_slot = static_cast<int>(vol_hash - g.slot_vol_base);
            return true;
        }
    }
    return false;
}

inline bool find_slot_by_handle(int32_t handle, int& out_g, int& out_slot) noexcept {
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        const auto& g = leonida::kGarages[i];
        if (handle >= g.slot_handle_base && handle < g.slot_handle_base + g.slot_count) {
            out_g    = static_cast<int>(i);
            out_slot = handle - g.slot_handle_base;
            return true;
        }
    }
    return false;
}

inline int find_any_garage_hash(uint32_t hash) noexcept {
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        const auto& g = leonida::kGarages[i];
        if (hash == g.prop_hash || hash == g.in1_hash || hash == g.in2_hash || hash == g.rea_hash) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

inline uint32_t remap_hash(uint32_t hash) noexcept {
    for (size_t i = 0; i < leonida::kGarageCount; ++i) {
        const auto& g = leonida::kGarages[i];
        if (hash == g.prop_hash) return kDonorPropHash;
        if (hash == g.in1_hash)  return kDonorIn1Hash;
        if (hash == g.in2_hash)  return kDonorIn2Hash;
    }
    if (hash == 0x204CFC5Bu) return kDonorInnerLegacy;
    return hash;
}

inline void touch_garage_idx(int gi) noexcept {
    if (gi >= 0 && static_cast<size_t>(gi) < leonida::kGarageCount) {
        g_last_touched_garage.store(gi, std::memory_order_relaxed);
        g_last_touched_ms.store(now_ms(), std::memory_order_relaxed);
    }
}

inline void touch_garage_if_match(uint32_t hash) noexcept {
    const int gi = find_any_garage_hash(hash);
    if (gi >= 0) touch_garage_idx(gi);
}

inline uint32_t compute_garage_state_flags(int gi) noexcept {
    const auto& g  = leonida::kGarages[static_cast<size_t>(gi)];
    const auto& rt = g_rt[static_cast<size_t>(gi)];
    uint32_t flags = rt.state_flags.load(std::memory_order_relaxed);
    if (rt.owned.load(std::memory_order_relaxed)) {
        flags |= (1u << 7);  // OWNED (bit 7)
        const int32_t free_sp = rt.free_spots.load(std::memory_order_relaxed);
        if (free_sp == 0xFF) {
            flags |= (1u << 12);  // Parking Full (bit 12)
        } else if (free_sp >= 1 && free_sp <= g.slot_count) {
            flags &= ~(1u << 12);
        }
    } else {
        flags &= ~(1u << 7);
        flags &= ~(1u << 12);
    }
    return flags;
}

// ---------------------------------------------------------------------------
// Zone Event Queue
// ---------------------------------------------------------------------------
void enqueue_zone_ev(uint32_t rea_hash, uint32_t tag, uint32_t entered) noexcept {
    std::lock_guard<std::mutex> lk(g_ev_mtx);
    if (g_ev_count >= g_ev_queue.size()) {
        g_ev_head = (g_ev_head + 1) % g_ev_queue.size();
        --g_ev_count;
    }
    g_ev_queue[g_ev_tail] = PendingZoneEv{ g_ev_next_seq++, rea_hash, tag, entered, now_ms(), false, 0u };
    g_ev_tail = (g_ev_tail + 1) % g_ev_queue.size();
    ++g_ev_count;
}

void prune_zone_ev_locked(int64_t now) noexcept {
    std::array<PendingZoneEv, 128> kept{};
    size_t k = 0;
    for (size_t i = 0; i < g_ev_count; ++i) {
        const auto& ev = g_ev_queue[(g_ev_head + i) % g_ev_queue.size()];
        if (!ev.delivered && (now - ev.enqueued_ms) <= 5000) {
            kept[k++] = ev;
        }
    }
    for (size_t i = 0; i < k; ++i) g_ev_queue[i] = kept[i];
    g_ev_head  = 0;
    g_ev_tail  = k % g_ev_queue.size();
    g_ev_count = k;
}

void clear_zone_ev_for(uint32_t rea_hash) noexcept {
    std::lock_guard<std::mutex> lk(g_ev_mtx);
    std::array<PendingZoneEv, 128> kept{};
    size_t k = 0;
    for (size_t i = 0; i < g_ev_count; ++i) {
        const auto& ev = g_ev_queue[(g_ev_head + i) % g_ev_queue.size()];
        if (ev.rea_hash != rea_hash) kept[k++] = ev;
    }
    for (size_t i = 0; i < k; ++i) g_ev_queue[i] = kept[i];
    g_ev_head  = 0;
    g_ev_tail  = k % g_ev_queue.size();
    g_ev_count = k;
}

void apply_owned_state(int gi, bool nowOwned) noexcept {
    if (gi < 0 || static_cast<size_t>(gi) >= leonida::kGarageCount) return;
    const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
    auto& rt      = g_rt[static_cast<size_t>(gi)];
    const bool wasOwned = rt.owned.exchange(nowOwned, std::memory_order_relaxed);
    if (!wasOwned && nowOwned) {
        const uint32_t m = rt.zone_mask.load(std::memory_order_relaxed);
        if (m & 1u) enqueue_zone_ev(g.rea_hash, kTagExtended, 1u);
        if (m & 2u) enqueue_zone_ev(g.rea_hash, kTagProperty, 1u);
        if (m & 4u) {
            enqueue_zone_ev(g.rea_hash, kTagInterior,  1u);
            enqueue_zone_ev(g.rea_hash, kTagGarageVeh, 1u);
            enqueue_zone_ev(g.rea_hash, kTagGarageIn,  1u);
        }
    } else if (wasOwned && !nowOwned) {
        clear_zone_ev_for(g.rea_hash);
        rt.state_flags.store(0u, std::memory_order_relaxed);
        rt.free_spots.store(-1, std::memory_order_relaxed);
    }
}

void apply_zone_mask(int gi, uint32_t mask) noexcept {
    if (gi < 0 || static_cast<size_t>(gi) >= leonida::kGarageCount) return;
    const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
    auto& rt      = g_rt[static_cast<size_t>(gi)];
    const uint32_t prev = rt.zone_mask.exchange(mask, std::memory_order_relaxed);
    if (prev != mask) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[LEONIDA] ZONE_MASK(%s): %u -> %u", g.id, prev, mask);
        log_info(buf);
        if (rt.owned.load(std::memory_order_relaxed)) {
            const uint32_t enteredBits = mask & ~prev;
            const uint32_t exitedBits  = prev & ~mask;
            if (enteredBits & 1u) enqueue_zone_ev(g.rea_hash, kTagExtended,  1u);
            if (enteredBits & 2u) enqueue_zone_ev(g.rea_hash, kTagProperty,  1u);
            if (enteredBits & 4u) {
                // Vanilla Atlantic Court (misc.zmt.xml): 0xC604915F shares exact bay volume with INTERIOR!
                enqueue_zone_ev(g.rea_hash, kTagInterior,  1u);
                enqueue_zone_ev(g.rea_hash, kTagGarageVeh, 1u);
                enqueue_zone_ev(g.rea_hash, kTagGarageIn,  1u);
            }
            if (exitedBits & 4u) {
                // Driving out of bay: kTagGarageVeh enter=0 IMMEDIATELY invokes T12555::v10 (f_8e7710) UNPARK!
                enqueue_zone_ev(g.rea_hash, kTagGarageVeh, 0u);
                enqueue_zone_ev(g.rea_hash, kTagGarageIn,  0u);
                enqueue_zone_ev(g.rea_hash, kTagInterior,  0u);
            }
            if (exitedBits & 2u) enqueue_zone_ev(g.rea_hash, kTagProperty, 0u);
            if (exitedBits & 1u) enqueue_zone_ev(g.rea_hash, kTagExtended, 0u);
        }
    }
}

// ---------------------------------------------------------------------------
// Core Unlock / Discovery / Real-Estate Hooks
// ---------------------------------------------------------------------------
uint8_t detour_estate_cb(void* box, const void* elem) { return orig_estate_cb(box, elem); }
uint8_t detour_flag_set(uint32_t hash, uint32_t arg1) { touch_garage_if_match(hash); return orig_flag_set(remap_hash(hash), arg1); }
uint8_t detour_unlocked(uint32_t hash, uint32_t arg1) { touch_garage_if_match(hash); return orig_unlocked(remap_hash(hash), arg1); }
uint8_t detour_visible(uint32_t hash, uint32_t arg1)  { touch_garage_if_match(hash); return orig_visible(remap_hash(hash), arg1); }

uint8_t detour_inv_unlock_check(uint32_t item_hash, const uint8_t* flag_ptr, void* ctx) {
    const int gi = find_any_garage_hash(item_hash);
    if (gi >= 0) {
        touch_garage_idx(gi);
        orig_inv_unlock_check(remap_hash(item_hash), flag_ptr, ctx);
        return 1u;
    }
    return orig_inv_unlock_check(item_hash, flag_ptr, ctx);
}

uint8_t detour_is_discovered(uint32_t loc_hash) {
    const int gi = find_by_rea(loc_hash);
    if (gi >= 0) {
        touch_garage_idx(gi);
        if (cnt_disc_log.fetch_add(1) < 8) {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "[LEONIDA] IS_DISCOVERED(%s 0x%08X) -> true",
                leonida::kGarages[static_cast<size_t>(gi)].id, loc_hash);
            log_info(buf);
        }
        return 1;
    }
    return orig_is_discovered(loc_hash);
}

uint8_t detour_set_discovered(uint32_t loc_hash, uint8_t discovered, uint32_t reason,
                              uint8_t notify, uint8_t play_ui) {
    const uint32_t silent = g_silent_disc_target.load(std::memory_order_relaxed);
    if (silent != 0u && loc_hash == silent) {
        notify  = 0u;
        play_ui = 0u;
    }
    return orig_set_discovered(loc_hash, discovered, reason, notify, play_ui);
}

void detour_anchor_wrap(ScrNativeCtx* ctx) {
    uint32_t loc_hash = 0;
    void* ret_ptr = nullptr;
    if (ctx && ctx->arg_count > 0 && ctx->args && ctx->ret) {
        loc_hash = static_cast<uint32_t>(ctx->args[0]);
        ret_ptr  = ctx->ret;
    }
    orig_anchor_wrap(ctx);
    const int gi = find_by_rea(loc_hash);
    if (gi >= 0 && ret_ptr) {
        touch_garage_idx(gi);
        const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
        float* out = static_cast<float*>(ret_ptr);
        out[0] = g.cx; out[1] = g.cy; out[2] = g.cz; out[3] = 0.0f;
    }
}

void detour_blip_set_text_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int32_t  blip_id   = static_cast<int32_t>(ctx->args[0]);
        const uint32_t text_hash = static_cast<uint32_t>(ctx->args[1]);

        // Multi-garage owned signal: -28100 .. -28163
        if (blip_id <= kSigOwnedBase && blip_id > kSigOwnedBase - static_cast<int32_t>(leonida::kGarageCount)) {
            const int gi = kSigOwnedBase - blip_id;
            apply_owned_state(gi, text_hash != 0u);
            return;
        }
        // Multi-garage zone mask signal: -28200 .. -28263
        if (blip_id <= kSigZoneBase && blip_id > kSigZoneBase - static_cast<int32_t>(leonida::kGarageCount)) {
            const int gi = kSigZoneBase - blip_id;
            apply_zone_mask(gi, text_hash);
            return;
        }
        // Multi-garage blip clear signal: -28300 .. -28363
        if (blip_id <= kSigClearBase && blip_id > kSigClearBase - static_cast<int32_t>(leonida::kGarageCount)) {
            const int gi = kSigClearBase - blip_id;
            g_rt[static_cast<size_t>(gi)].blip_id.store(0, std::memory_order_relaxed);
            return;
        }

        // Legacy v1.0.2 compatibility signals -> garage[0]
        if (blip_id == 0 && (text_hash == kLegacyOwnedFalse || text_hash == kLegacyOwnedTrue)) {
            apply_owned_state(0, text_hash == kLegacyOwnedTrue);
            return;
        }
        if (blip_id == kLegacyZoneMask) {
            apply_zone_mask(0, text_hash);
            return;
        }
        if (blip_id == kLegacyBlipClear) {
            g_rt[0].blip_id.store(0, std::memory_order_relaxed);
            return;
        }

        // Shared signals
        if (blip_id == kSigBlipCharHash && text_hash != 0u) {
            const uint32_t prev = g_player_char_hash.exchange(text_hash, std::memory_order_relaxed);
            if (prev != text_hash) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] PLAYER_CHAR_HASH -> 0x%08X", text_hash);
                log_info(buf);
            }
            return;
        }
        if (blip_id == kSigSilentDisc) {
            g_silent_disc_target.store(text_hash, std::memory_order_relaxed);
            return;
        }
        if (blip_id == kSigAllowParkingBlip) {
            g_allow_parking_blip.store(text_hash != 0u, std::memory_order_relaxed);
            return;
        }

        // Capture real blip ID for any custom garage
        if (blip_id > 0) {
            const int gi = find_by_rea(text_hash);
            if (gi >= 0) {
                g_rt[static_cast<size_t>(gi)].blip_id.store(blip_id, std::memory_order_relaxed);
                char buf[160];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] BLIP_ID(%s) -> %d",
                    leonida::kGarages[static_cast<size_t>(gi)].id, blip_id);
                log_info(buf);
            }
        }
    }
    orig_blip_set_text(ctx);
}

void detour_assigned_slot_wrap(ScrNativeCtx* ctx) {
    uint32_t loc_hash = 0;
    void* ret_ptr = nullptr;
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        loc_hash = static_cast<uint32_t>(ctx->args[0]);
        ret_ptr  = ctx->ret;
    }
    orig_assigned_slot(ctx);
    const int gi = find_by_rea(loc_hash);
    if (gi >= 0 && ret_ptr) {
        touch_garage_idx(gi);
        const int32_t blip_id = g_rt[static_cast<size_t>(gi)].blip_id.load(std::memory_order_relaxed);
        if (blip_id > 0) *static_cast<int64_t*>(ret_ptr) = static_cast<int64_t>(blip_id);
    }
}

void detour_owned_items_wrap(ScrNativeCtx* ctx) {
    void* ret_ptr = (ctx && ctx->ret) ? ctx->ret : nullptr;
    orig_owned_items(ctx);
    if (!ret_ptr) return;

    const uintptr_t arr = *static_cast<uintptr_t*>(ret_ptr);
    if (arr <= 0x10000ULL) return;
    uint32_t* w = reinterpret_cast<uint32_t*>(arr);
    uint32_t len = w[2];
    const uint32_t cap = w[3], elem_sz = w[4];
    if (elem_sz != 4u || cap > 4096u) return;

    uint32_t* elems = reinterpret_cast<uint32_t*>(arr + 0x28);
    for (uint32_t i = 0; i < len; ++i) {
        if (elems[i] != 0u && find_by_rea(elems[i]) < 0) {
            g_sample_owned_estate.store(elems[i], std::memory_order_relaxed);
            break;
        }
    }

    for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
        if (!g_rt[gi].owned.load(std::memory_order_relaxed)) continue;
        const uint32_t rh = leonida::kGarages[gi].rea_hash;
        bool exists = false;
        for (uint32_t i = 0; i < len; ++i) {
            if (elems[i] == rh) { exists = true; break; }
        }
        if (!exists && len < cap) {
            elems[len++] = rh;
        }
    }
    w[2] = len;
}

struct EnumProxyCtx {
    EstateEnumCallback* orig_cb;
    std::array<bool, leonida::kGarageCount> seen{};
    bool stopped = false;
};

uint8_t invoke_estate_enum_cb(EstateEnumCallback* cb, uint32_t rea_hash) {
    if (!cb || !cb->fn) return 1u;
    if (cb->ctx) {
        return reinterpret_cast<uint8_t(*)(void*, uint32_t)>(cb->fn)(cb->ctx, rea_hash);
    }
    return reinterpret_cast<uint8_t(*)(uint32_t)>(cb->fn)(rea_hash);
}

uint8_t enum_owned_proxy_fn(void* raw_ctx, uint32_t rea_hash) {
    auto* p = static_cast<EnumProxyCtx*>(raw_ctx);
    const int gi = find_by_rea(rea_hash);
    if (gi >= 0) p->seen[static_cast<size_t>(gi)] = true;
    const uint8_t cont = invoke_estate_enum_cb(p->orig_cb, rea_hash);
    if (cont == 0u) p->stopped = true;
    return cont;
}

void detour_enum_owned_estates(const uint32_t* filter_ptr, uint32_t owner_hash, uint8_t exact_match, EstateEnumCallback* cb) {
    if (!cb || !cb->fn) {
        orig_enum_owned_estates(filter_ptr, owner_hash, exact_match, cb);
        return;
    }

    EnumProxyCtx proxy{};
    proxy.orig_cb = cb;

    EstateEnumCallback proxy_cb{};
    proxy_cb.ctx   = &proxy;
    proxy_cb.fn    = reinterpret_cast<void*>(&enum_owned_proxy_fn);
    proxy_cb.meta1 = cb->meta1;
    proxy_cb.meta2 = cb->meta2;

    orig_enum_owned_estates(filter_ptr, owner_hash, exact_match, &proxy_cb);
    if (proxy.stopped) return;

    // Respect per-character owner_hash queries (0 = all characters; matches PLAYER::_GET_PLAYER_CHARACTER_HASH)
    const uint32_t cur_char = g_player_char_hash.load(std::memory_order_relaxed);
    if (owner_hash != 0u && cur_char != 0u && owner_hash != cur_char) return;

    // Mirror 0x014D9D80 (ReaTypeMatch) for custom garages (type_mask = 4u / 0x04000000 in realestate_data.zmt)
    constexpr uint32_t kGarageTypeMask = 4u;
    const uint32_t filter = filter_ptr ? *filter_ptr : 0u;
    const bool type_ok = (filter == 0u) ? true
                       : (exact_match != 0u ? (kGarageTypeMask == filter)
                                            : ((kGarageTypeMask & filter) != 0u));
    if (!type_ok) return;

    for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
        if (!g_rt[gi].owned.load(std::memory_order_relaxed)) continue;
        if (proxy.seen[gi]) continue;

        const uint32_t rh = leonida::kGarages[gi].rea_hash;
        const uint8_t cont = invoke_estate_enum_cb(cb, rh);
        if (cnt_enum_log.fetch_add(1) < 25) {
            char buf[192];
            std::snprintf(buf, sizeof(buf),
                "[LEONIDA] ENUM_OWNED inject %s (0x%08X) filter=%u exact=%u owner=0x%08X char=0x%08X -> cont=%u",
                leonida::kGarages[gi].id, rh, filter, static_cast<unsigned>(exact_match),
                owner_hash, cur_char,
                static_cast<unsigned>(cont));
            log_info(buf);
        }
        if (cont == 0u) break;
    }
}

void push_estate_tag(uintptr_t& arr, uint32_t rea_hash, uint32_t tag_hash) noexcept {
    if (arr <= 0x10000ULL || !has_estate_cb || !orig_estate_cb) return;
    const uint32_t* w = reinterpret_cast<const uint32_t*>(arr);
    const uint32_t len = w[2], elem_sz = w[4];
    if (elem_sz < 12u || elem_sz > 64u || len > 256u) return;
    for (uint32_t i = 0; i < len; ++i) {
        const uint32_t* e = reinterpret_cast<const uint32_t*>(arr + 0x28 + static_cast<size_t>(i) * elem_sz);
        if (e[0] == rea_hash && e[1] == tag_hash) return;
    }
    alignas(16) uint32_t entry[16] = {};
    entry[0] = rea_hash; entry[1] = tag_hash; entry[2] = 0u;
    uintptr_t* pArr = &arr;
    orig_estate_cb(&pArr, entry);
}

void inject_cur_estates(void* ret_ptr) noexcept {
    if (!ret_ptr || !has_estate_cb || !orig_estate_cb) return;
    uintptr_t arr = *static_cast<uintptr_t*>(ret_ptr);
    if (arr <= 0x10000ULL) return;
    const uint32_t orig_len = reinterpret_cast<uint32_t*>(arr)[2];

    bool any_injected = false;
    for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
        if (!g_rt[gi].owned.load(std::memory_order_relaxed)) continue;
        const uint32_t mask = g_rt[gi].zone_mask.load(std::memory_order_relaxed);
        if (mask == 0u) continue;
        const uint32_t rh = leonida::kGarages[gi].rea_hash;
        if (mask & 1u) push_estate_tag(arr, rh, kTagExtended);
        if (mask & 2u) push_estate_tag(arr, rh, kTagProperty);
        if (mask & 4u) {
            push_estate_tag(arr, rh, kTagInterior);
            push_estate_tag(arr, rh, kTagGarageVeh);
            push_estate_tag(arr, rh, kTagGarageIn);
        }
        any_injected = true;
    }

    if (any_injected) {
        *static_cast<uintptr_t*>(ret_ptr) = arr;
        if (cnt_cur_est_log.fetch_add(1) < 12) {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "[LEONIDA] CUR_ESTATES enjekte (len %u -> %u)",
                orig_len, reinterpret_cast<uint32_t*>(arr)[2]);
            log_info(buf);
        }
    }
}

void detour_cur_owned_estates_wrap(ScrNativeCtx* ctx) {
    void* ret_ptr = (ctx && ctx->ret) ? ctx->ret : nullptr;
    orig_cur_estates(ctx);
    inject_cur_estates(ret_ptr);
}

void detour_cur_owned_for_char_wrap(ScrNativeCtx* ctx) {
    void* ret_ptr = (ctx && ctx->ret) ? ctx->ret : nullptr;
    orig_cur_estates_char(ctx);
    inject_cur_estates(ret_ptr);
}

void detour_owner_chars_wrap(ScrNativeCtx* ctx) {
    uint32_t loc_hash = 0;
    void* ret_ptr = nullptr;
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        loc_hash = static_cast<uint32_t>(ctx->args[0]);
        ret_ptr  = ctx->ret;
    }
    orig_owner_chars(ctx);
    const int gi = find_by_rea(loc_hash);
    if (gi < 0 || !ret_ptr || !g_rt[static_cast<size_t>(gi)].owned.load(std::memory_order_relaxed)) return;

    uintptr_t arr = *static_cast<uintptr_t*>(ret_ptr);
    if (arr > 0x10000ULL && reinterpret_cast<uint32_t*>(arr)[2] > 0u) return;

    uint32_t fallback_est = g_sample_owned_estate.load(std::memory_order_relaxed);
    if (fallback_est == 0u) fallback_est = kDonorReaHash;
    const uint64_t saved_arg0 = ctx->args[0];
    ctx->args[0] = static_cast<uint64_t>(fallback_est);
    orig_owner_chars(ctx);
    ctx->args[0] = saved_arg0;

    if (cnt_owner_char_log.fetch_add(1) < 10) {
        uintptr_t arr2 = *static_cast<uintptr_t*>(ret_ptr);
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[LEONIDA] OWNER_CHARS(0x%08X) -> fallback(0x%08X) len=%u",
            loc_hash, fallback_est, (arr2 > 0x10000ULL) ? reinterpret_cast<uint32_t*>(arr2)[2] : 0u);
        log_info(buf);
    }
}

// ---------------------------------------------------------------------------
// Virtual Slot SCRIPT_AREA & Zone Event Injection Hooks
// ---------------------------------------------------------------------------
void detour_area_from_hash_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        int gi = -1, slot_idx = -1;
        if (find_slot_by_vol(h, gi, slot_idx)) {
            const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
            const int32_t synth = g.slot_handle_base + slot_idx;
            *static_cast<int64_t*>(ctx->ret) = static_cast<int64_t>(synth);
            if (cnt_area_log.fetch_add(1) < 30) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] SCRIPT_AREA %s#%d (0x%08X -> 0x%08X)",
                    g.id, slot_idx + 1, h, static_cast<uint32_t>(synth));
                log_info(buf);
            }
            return;
        }
    }
    orig_area_from_hash(ctx);
}

void detour_area_pos_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int32_t h = static_cast<int32_t>(ctx->args[0]);
        int gi = -1, slot_idx = -1;
        if (find_slot_by_handle(h, gi, slot_idx)) {
            const auto& p = leonida::kGarages[static_cast<size_t>(gi)].slots[static_cast<size_t>(slot_idx)];
            float* out = static_cast<float*>(ctx->ret);
            out[0] = p.x; out[1] = p.y; out[2] = p.z; out[3] = 0.0f;
            return;
        }
    }
    orig_area_pos(ctx);
}

void detour_point_in_area_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int32_t h = static_cast<int32_t>(ctx->args[0]);
        int gi = -1, slot_idx = -1;
        if (find_slot_by_handle(h, gi, slot_idx)) {
            const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
            const float* pt = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ctx->args) + 8);
            const bool inside = (pt[0] >= g.int_min_x && pt[0] <= g.int_max_x) &&
                                (pt[1] >= g.int_min_y && pt[1] <= g.int_max_y) &&
                                (pt[2] >= g.int_min_z && pt[2] <= g.int_max_z);
            *static_cast<uint64_t*>(ctx->ret) = inside ? 1ULL : 0ULL;
            return;
        }
    }
    orig_point_in_area(ctx);
}

void detour_dequeue_events_wrap(ScrNativeCtx* ctx) {
    int32_t  group      = -1;
    int32_t* count_ptr  = nullptr;
    int32_t* span_ptr   = nullptr;
    int32_t  span_len   = 0;
    int32_t  prev_count = 0;

    if (ctx && ctx->args) {
        group     = static_cast<int32_t>(ctx->args[0]);
        count_ptr = reinterpret_cast<int32_t*>(ctx->args[1]);
        span_ptr  = reinterpret_cast<int32_t*>(ctx->args[2]);
        span_len  = static_cast<int32_t>(ctx->args[3]);
        if (group == kEventEstateGroup && count_ptr) {
            prev_count = *count_ptr;
            if (prev_count == 0) {
                std::lock_guard<std::mutex> lk(g_ev_mtx);
                prune_zone_ev_locked(now_ms());
                g_active_ev_count = 0;
                g_loop_proj_seq   = 0;
            }
        }
    }

    orig_dequeue_events(ctx);

    if (!ctx || !ctx->args || !ctx->ret || group != kEventEstateGroup) return;
    if (*static_cast<uint64_t*>(ctx->ret) != 0ULL) return;
    if (!count_ptr || !span_ptr || span_len < 1 || span_len > 64) return;
    if (g_player_char_hash.load(std::memory_order_relaxed) == 0u) return;

    const int32_t cur_count = *count_ptr;
    const int32_t orig_batch = cur_count - prev_count;
    if (orig_batch < 0) return;

    uint32_t injected = 0u;
    uint32_t max_try  = 0u;
    bool     has_more = false;
    int32_t  next_idx = cur_count;
    int32_t  batch_count = orig_batch;

    {
        std::lock_guard<std::mutex> lk(g_ev_mtx);
        if (g_ev_count == 0) return;

        // Check if any undelivered events remain unprojected in this while(local_5) loop
        bool any_remaining = false;
        for (size_t i = 0; i < g_ev_count; ++i) {
            const auto& ev = g_ev_queue[(g_ev_head + i) % g_ev_queue.size()];
            if (!ev.delivered && ev.seq > g_loop_proj_seq) { any_remaining = true; break; }
        }
        if (!any_remaining) return;

        // If engine's batch filled span_len completely, request one more loop pass without dropping events
        if (batch_count >= span_len) {
            *static_cast<uint64_t*>(ctx->ret) = 1ULL;
            if (cnt_ev_proj_log.fetch_add(1) < 25) {
                char buf[160];
                std::snprintf(buf, sizeof(buf),
                    "[LEONIDA] DEQUEUE_FULL orig_batch=%d span=%d prev=%d -> requesting extra pass",
                    orig_batch, span_len, prev_count);
                log_info(buf);
            }
            return;
        }

        // Project undelivered events WITHOUT deleting them until GET_EVENT_DATA actually delivers them!
        for (size_t i = 0; i < g_ev_count; ++i) {
            auto& ev = g_ev_queue[(g_ev_head + i) % g_ev_queue.size()];
            if (ev.delivered || ev.seq <= g_loop_proj_seq) continue;

            if (batch_count < span_len && g_active_ev_count < kMaxActiveBatch) {
                ++ev.proj_count;
                if (ev.proj_count > max_try) max_try = ev.proj_count;
                g_loop_proj_seq = ev.seq;

                span_ptr[batch_count] = kEventEstateZone;
                g_active_batch[g_active_ev_count++] = ActiveZoneEv{
                    next_idx, ev.seq, ev.rea_hash, ev.tag, ev.entered, ev.proj_count, false
                };
                ++batch_count;
                ++next_idx;
                ++injected;
            } else {
                has_more = true;
                break;
            }
        }
    }

    if (injected > 0u) {
        *count_ptr = next_idx;
        if (has_more) *static_cast<uint64_t*>(ctx->ret) = 1ULL;
        if (cnt_ev_proj_log.fetch_add(1) < 40) {
            char buf[192];
            std::snprintf(buf, sizeof(buf),
                "[LEONIDA] DEQUEUE_PROJ +%u (orig_batch=%d prev=%d -> cur=%d) try=%u more=%u",
                injected, orig_batch, prev_count, next_idx, max_try, has_more ? 1u : 0u);
            log_info(buf);
        }
    }
}

void detour_get_event_data_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->args && ctx->ret) {
        const int32_t group = static_cast<int32_t>(ctx->args[0]);
        const int32_t idx   = static_cast<int32_t>(ctx->args[1]);
        void* buf_ptr       = reinterpret_cast<void*>(ctx->args[2]);
        const int32_t sz    = static_cast<int32_t>(ctx->args[3]);

        if (group == kEventEstateGroup && sz == 20 && buf_ptr) {
            bool matched = false, should_log = false;
            uint32_t rea_hash = 0, tag = 0, entered = 0, proj_try = 0;
            {
                std::lock_guard<std::mutex> lk(g_ev_mtx);
                for (size_t i = 0; i < g_active_ev_count; ++i) {
                    if (g_active_batch[i].idx == idx) {
                        const uint64_t seq = g_active_batch[i].seq;
                        rea_hash = g_active_batch[i].rea_hash;
                        tag      = g_active_batch[i].tag;
                        entered  = g_active_batch[i].entered;
                        proj_try = g_active_batch[i].proj_count;
                        if (!g_active_batch[i].logged) {
                            g_active_batch[i].logged = true;
                            should_log = true;
                        }
                        // Confirm delivery in g_ev_queue so subsequent loops prune it cleanly
                        for (size_t q = 0; q < g_ev_count; ++q) {
                            auto& qev = g_ev_queue[(g_ev_head + q) % g_ev_queue.size()];
                            if (qev.seq == seq) { qev.delivered = true; break; }
                        }
                        matched = true;
                        break;
                    }
                }
            }
            if (matched) {
                const uint32_t ch = g_player_char_hash.load(std::memory_order_relaxed);
                const uint32_t ev[5] = { ch, rea_hash, tag, 0u, entered };
                std::memcpy(buf_ptr, ev, sizeof(ev));
                *static_cast<int64_t*>(ctx->ret) = 0;
                if (should_log && cnt_ev_log.fetch_add(1) < 120) {
                    char msg[192];
                    std::snprintf(msg, sizeof(msg),
                        "[LEONIDA] SYNTH_EVENT 1810711807 -> loc=0x%08X tag=0x%08X enter=%u (try=%u)",
                        rea_hash, tag, entered, proj_try);
                    log_info(msg);
                }
                return;
            }
        }
    }
    orig_get_event_data(ctx);
}

// ---------------------------------------------------------------------------
// Pause Map Info Card, State Flags & Lot Index Hooks
// ---------------------------------------------------------------------------
void detour_find_blip_loc_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int gi = find_by_blip(static_cast<int32_t>(ctx->args[0]));
        if (gi >= 0) {
            const uint32_t rh = leonida::kGarages[static_cast<size_t>(gi)].rea_hash;
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(rh);
            if (cnt_find_blip_log.fetch_add(1) < 10) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] FIND_BLIP_LOC(%d) -> 0x%08X",
                    static_cast<int32_t>(ctx->args[0]), rh);
                log_info(buf);
            }
            return;
        }
    }
    orig_find_blip_loc(ctx);
}

void detour_find_blip_loc_idx_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int gi = find_by_blip(static_cast<int32_t>(ctx->args[0]));
        if (gi >= 0) {
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(leonida::kGarages[static_cast<size_t>(gi)].rea_hash);
            return;
        }
    }
    orig_find_blip_loc_idx(ctx);
}

void detour_get_blip_name_slot_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (find_by_rea(h) >= 0) {
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(h);
            return;
        }
    }
    orig_get_blip_name_slot(ctx);
}

void detour_get_or_create_blip_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int gi = find_by_rea(static_cast<uint32_t>(ctx->args[0]));
        if (gi >= 0) {
            const int32_t bid = g_rt[static_cast<size_t>(gi)].blip_id.load(std::memory_order_relaxed);
            if (bid > 0) {
                *static_cast<int64_t*>(ctx->ret) = static_cast<int64_t>(bid);
                return;
            }
        }
    }
    orig_get_or_create_blip(ctx);
}

void detour_try_get_loc_disp_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 3 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (find_by_rea(h) >= 0) {
            const uint64_t saved0 = ctx->args[0];
            uint8_t* out_ptr = reinterpret_cast<uint8_t*>(ctx->args[2]);
            ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
            orig_try_get_loc_disp(ctx);
            ctx->args[0] = saved0;

            if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out_ptr) {
                *reinterpret_cast<uint32_t*>(out_ptr + 0x08) = h;
                if (cnt_disp_log.fetch_add(1) < 10) {
                    char buf[160];
                    std::snprintf(buf, sizeof(buf), "[LEONIDA] LOC_DISPLAY_INFO(0x%08X, st=%u) OK",
                        h, static_cast<unsigned>(ctx->args[1] & 0xFFu));
                    log_info(buf);
                }
            }
            return;
        }
    }
    orig_try_get_loc_disp(ctx);
}

void detour_try_get_zone_disp_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 3 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (find_by_rea(h) >= 0) {
            const uint64_t saved0 = ctx->args[0];
            uint8_t* out_ptr = reinterpret_cast<uint8_t*>(ctx->args[2]);
            ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
            orig_try_get_zone_disp(ctx);
            ctx->args[0] = saved0;

            if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out_ptr) {
                *reinterpret_cast<uint32_t*>(out_ptr + 0x10) = h;
            }
            return;
        }
    }
    orig_try_get_zone_disp(ctx);
}

void detour_remap_rea_arg0(ScrNativeCtx* ctx, ScrNativeWrapFn* orig) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && find_by_rea(static_cast<uint32_t>(ctx->args[0])) >= 0) {
        const uint64_t saved0 = ctx->args[0];
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig(ctx);
        ctx->args[0] = saved0;
        return;
    }
    orig(ctx);
}

void detour_try_get_loc_cat_wrap(ScrNativeCtx* ctx)   { detour_remap_rea_arg0(ctx, orig_try_get_loc_cat); }
void detour_try_get_zone_cat_wrap(ScrNativeCtx* ctx)  { detour_remap_rea_arg0(ctx, orig_try_get_zone_cat); }
void detour_get_special_type_wrap(ScrNativeCtx* ctx)  { detour_remap_rea_arg0(ctx, orig_get_special_type); }
void detour_is_of_loc_type_wrap(ScrNativeCtx* ctx)    { detour_remap_rea_arg0(ctx, orig_is_of_loc_type); }
void detour_get_hash_loc_type_wrap(ScrNativeCtx* ctx) { detour_remap_rea_arg0(ctx, orig_get_hash_loc_type); }

void detour_set_state_flag_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int gi = find_by_rea(static_cast<uint32_t>(ctx->args[0]));
        if (gi >= 0) {
            const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
            g_rt[static_cast<size_t>(gi)].state_flags.fetch_or(1u << bit, std::memory_order_relaxed);
            return;
        }
    }
    orig_set_state_flag(ctx);
}

void detour_clear_state_flag_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int gi = find_by_rea(static_cast<uint32_t>(ctx->args[0]));
        if (gi >= 0) {
            const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
            g_rt[static_cast<size_t>(gi)].state_flags.fetch_and(~(1u << bit), std::memory_order_relaxed);
            return;
        }
    }
    orig_clear_state_flag(ctx);
}

void detour_get_state_flags_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int gi = find_by_rea(static_cast<uint32_t>(ctx->args[0]));
        if (gi >= 0) {
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(compute_garage_state_flags(gi));
            return;
        }
    }
    orig_get_state_flags(ctx);
}

void detour_is_state_flag_set_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret) {
        const int gi = find_by_rea(static_cast<uint32_t>(ctx->args[0]));
        if (gi >= 0) {
            const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
            const uint32_t flags = compute_garage_state_flags(gi);
            *static_cast<uint64_t*>(ctx->ret) = ((flags & (1u << bit)) != 0u) ? 1ULL : 0ULL;
            return;
        }
    }
    orig_is_state_flag_set(ctx);
}

void detour_get_lot_index_wrap(ScrNativeCtx* ctx) {
    uint32_t est_hash = 0;
    void* ret_ptr = nullptr;
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        est_hash = static_cast<uint32_t>(ctx->args[0]);
        ret_ptr  = ctx->ret;
    }
    orig_get_lot_index(ctx);
    const int gi = find_by_rea(est_hash);
    if (gi >= 0 && ret_ptr) {
        const uint16_t raw = *static_cast<const uint16_t*>(ret_ptr);
        const int32_t free_sp = static_cast<int32_t>(raw & 0xFFu);
        const int32_t prev = g_rt[static_cast<size_t>(gi)].free_spots.exchange(free_sp, std::memory_order_relaxed);
        if (prev != free_sp && cnt_lot_log.fetch_add(1) < 40) {
            char buf[160];
            if (free_sp == 0xFF) {
                std::snprintf(buf, sizeof(buf), "[LEONIDA] LOT_INDEX(%s) -> raw=0x%04X bos_slot=0 (DOLU)",
                    leonida::kGarages[static_cast<size_t>(gi)].id, raw);
            } else {
                std::snprintf(buf, sizeof(buf), "[LEONIDA] LOT_INDEX(%s) -> raw=0x%04X bos_slot=%d",
                    leonida::kGarages[static_cast<size_t>(gi)].id, raw, free_sp);
            }
            log_info(buf);
        }
    }
}

// ---------------------------------------------------------------------------
// Multi-Garage Pause Map Legend Injection (VEHICLES -> GARAGES)
// ---------------------------------------------------------------------------
void record_garage_legend_cat(uint32_t cat_hash) noexcept {
    if (cat_hash == 0u) return;
    for (auto& slot : g_garage_legend_cats) {
        uint32_t cur = slot.load(std::memory_order_relaxed);
        if (cur == cat_hash) return;
        if (cur == 0u && slot.compare_exchange_strong(cur, cat_hash, std::memory_order_relaxed)) return;
    }
}

bool is_garage_legend_cat(uint32_t cat_hash) noexcept {
    if (cat_hash == kCatGaragesMain || cat_hash == kCatGaragesAlt) return true;
    for (const auto& slot : g_garage_legend_cats) {
        if (slot.load(std::memory_order_relaxed) == cat_hash) return true;
    }
    return false;
}

void detour_try_get_loc_entries_wrap(ScrNativeCtx* ctx) {
    uint32_t cat_hash = 0;
    uint8_t* out_ok   = nullptr;
    LocEntriesSpan* span = nullptr;
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret) {
        cat_hash = static_cast<uint32_t>(ctx->args[0]);
        out_ok   = reinterpret_cast<uint8_t*>(ctx->args[1]);
        span     = static_cast<LocEntriesSpan*>(ctx->ret);
    }

    orig_try_get_loc_entries(ctx);

    if (!out_ok || *out_ok == 0u || !span || !span->ptr || span->elem_sz != 32u) return;
    if (span->count == 0u || span->count >= kLegendMaxEntries) return;

    int donor_idx = -1;
    std::array<bool, leonida::kGarageCount> present{};
    for (uint32_t i = 0; i < span->count; ++i) {
        const uint32_t h = *reinterpret_cast<const uint32_t*>(span->ptr + static_cast<size_t>(i) * 32u);
        if (h == kDonorReaHash) donor_idx = static_cast<int>(i);
        const int gi = find_by_rea(h);
        if (gi >= 0) present[static_cast<size_t>(gi)] = true;
    }

    if (donor_idx < 0 && (cat_hash == kCatGaragesMain || cat_hash == kCatGaragesAlt)) {
        donor_idx = 0;
    }
    if (donor_idx < 0) return;

    record_garage_legend_cat(cat_hash);

    std::array<size_t, leonida::kGarageCount> to_add{};
    size_t add_count = 0;
    for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
        if (present[gi]) continue;
        if (cat_hash == kCatGaragesMain && !g_rt[gi].owned.load(std::memory_order_relaxed)) continue;
        if (span->count + add_count >= kLegendMaxEntries) break;
        to_add[add_count++] = gi;
    }
    if (add_count == 0) return;

    const uint32_t ringIdx = g_legend_ring.fetch_add(1, std::memory_order_relaxed) & (kLegendRingSize - 1u);
    uint8_t* dstBuf = g_legend_bufs[ringIdx];
    const size_t origBytes = static_cast<size_t>(span->count) * 32u;
    std::memcpy(dstBuf, span->ptr, origBytes);

    const uint8_t* donorElem = span->ptr + static_cast<size_t>(donor_idx) * 32u;
    const float* df = reinterpret_cast<const float*>(donorElem + 0x10);
    const bool has_vec = std::isfinite(df[0]) && std::isfinite(df[1]) && std::isfinite(df[2]) &&
                         (std::fabs(df[0]) > 1.0f || std::fabs(df[1]) > 1.0f);

    for (size_t a = 0; a < add_count; ++a) {
        const auto& g = leonida::kGarages[to_add[a]];
        uint8_t* newElem = dstBuf + origBytes + a * 32u;
        std::memcpy(newElem, donorElem, 32u);
        *reinterpret_cast<uint32_t*>(newElem + 0x00) = g.rea_hash;
        if (has_vec) {
            float* nf = reinterpret_cast<float*>(newElem + 0x10);
            nf[0] = g.cx; nf[1] = g.cy; nf[2] = g.cz; nf[3] = 0.0f;
        }
    }

    span->ptr   = dstBuf;
    span->count = span->count + static_cast<uint32_t>(add_count);

    if (cnt_entries_log.fetch_add(1) < 10) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[LEONIDA] LEGEND_ENTRIES(cat=0x%08X) +%zu -> %u",
            cat_hash, add_count, span->count);
        log_info(buf);
    }
}

void detour_try_get_loc_cnt_wrap(ScrNativeCtx* ctx) {
    uint32_t cat_hash = 0;
    int32_t* out_cnt  = nullptr;
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        cat_hash = static_cast<uint32_t>(ctx->args[0]);
        out_cnt  = reinterpret_cast<int32_t*>(ctx->args[1]);
    }
    orig_try_get_loc_cnt(ctx);
    if (ctx && ctx->ret && *static_cast<uint64_t*>(ctx->ret) != 0ULL &&
        out_cnt && *out_cnt > 0 && is_garage_legend_cat(cat_hash)) {
        int32_t extra = 0;
        for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
            if (cat_hash == kCatGaragesMain && !g_rt[gi].owned.load(std::memory_order_relaxed)) continue;
            ++extra;
        }
        *out_cnt = *out_cnt + extra;
    }
}

void detour_get_group_members_wrap(ScrNativeCtx* ctx) {
    uint32_t grp_hash = 0;
    void* ret_ptr = nullptr;
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        grp_hash = static_cast<uint32_t>(ctx->args[0]);
        ret_ptr  = ctx->ret;
    }
    orig_get_group_members(ctx);
    if (!ret_ptr) return;

    const uintptr_t arr = *static_cast<uintptr_t*>(ret_ptr);
    if (arr <= 0x10000ULL) return;
    uint32_t* w = reinterpret_cast<uint32_t*>(arr);
    uint32_t len = w[2];
    const uint32_t cap = w[3], elem_sz = w[4];
    if (elem_sz != 4u || cap > 4096u || len == 0u) return;

    uint32_t* elems = reinterpret_cast<uint32_t*>(arr + 0x28);
    bool hasDonor = false;
    for (uint32_t i = 0; i < len; ++i) {
        if (elems[i] == kDonorReaHash) { hasDonor = true; break; }
    }
    if (!hasDonor) return;

    uint32_t added = 0;
    for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
        const uint32_t rh = leonida::kGarages[gi].rea_hash;
        bool exists = false;
        for (uint32_t i = 0; i < len; ++i) {
            if (elems[i] == rh) { exists = true; break; }
        }
        if (!exists && len < cap) {
            elems[len++] = rh;
            ++added;
        }
    }
    w[2] = len;

    if (added > 0 && cnt_grp_log.fetch_add(1) < 6) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[LEONIDA] GROUP_MEMBERS(grp=0x%08X) +%u -> %u", grp_hash, added, len);
        log_info(buf);
    }
}

void detour_try_get_loc_coords_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (find_by_rea(h) >= 0) {
            const uint64_t saved0 = ctx->args[0];
            uint32_t* out4 = reinterpret_cast<uint32_t*>(ctx->args[1]);
            ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
            orig_try_get_loc_coords(ctx);
            ctx->args[0] = saved0;
            if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out4) {
                out4[0] = h;
            }
            return;
        }
    }
    orig_try_get_loc_coords(ctx);
}

void detour_try_get_loc_name_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (find_by_rea(h) >= 0) {
            uint32_t* out_name = reinterpret_cast<uint32_t*>(ctx->args[1]);
            if (out_name) *out_name = h;
            *static_cast<uint64_t*>(ctx->ret) = 1ULL;
            return;
        }
    }
    orig_try_get_loc_name(ctx);
}

// ---------------------------------------------------------------------------
// Blip Style/Sprite Guard & Real Estate App "View on Map" Focus
// ---------------------------------------------------------------------------
void detour_blip_set_style_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int32_t  blip_id = static_cast<int32_t>(ctx->args[0]);
        const uint32_t style_h = static_cast<uint32_t>(ctx->args[1]);
        if (find_by_blip(blip_id) >= 0) {
            const bool allowed = (style_h == kStyleForSale || style_h == kStyleOwnedBase ||
                                  style_h == kStyleOwnedGarage || style_h == kStyleOwnedAlt);
            if (!allowed) {
                if (cnt_blip_guard_log.fetch_add(1) < 10) {
                    char buf[160];
                    std::snprintf(buf, sizeof(buf), "[LEONIDA] KORUMA: BLIP_SET_STYLE(%d, 0x%08X) engellendi", blip_id, style_h);
                    log_info(buf);
                }
                if (ctx->ret) *static_cast<uint64_t*>(ctx->ret) = 1ULL;
                return;
            }
        }
    }
    orig_blip_set_style(ctx);
}

void detour_set_blip_sprite_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int32_t  blip_id  = static_cast<int32_t>(ctx->args[0]);
        const uint32_t sprite_h = static_cast<uint32_t>(ctx->args[1]);
        if (find_by_blip(blip_id) >= 0 && sprite_h != kSpriteGarage) {
            if (cnt_blip_guard_log.fetch_add(1) < 10) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] KORUMA: SET_BLIP_SPRITE(%d, 0x%08X) engellendi", blip_id, sprite_h);
                log_info(buf);
            }
            return;
        }
    }
    orig_set_blip_sprite(ctx);
}

void detour_attach_blip_loc_wrap(ScrNativeCtx* ctx) {
    orig_attach_blip_loc(ctx);
}

void detour_blip_add_coords_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args) {
        const uint32_t style_h = static_cast<uint32_t>(ctx->args[0]);
        if (style_h == kStyleParkingSlot) {
            if (g_allow_parking_blip.exchange(false, std::memory_order_relaxed)) {
                orig_blip_add_coords(ctx);
                return;
            }
            const float* pt = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ctx->args) + 8);
            for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
                const auto& g = leonida::kGarages[gi];
                const bool in_box =
                    (pt[0] >= g.int_min_x - 6.0f && pt[0] <= g.int_max_x + 6.0f) &&
                    (pt[1] >= g.int_min_y - 6.0f && pt[1] <= g.int_max_y + 6.0f) &&
                    (pt[2] >= g.int_min_z - 4.0f && pt[2] <= g.int_max_z + 4.0f);
                if (in_box) {
                    if (cnt_park_blip_log.fetch_add(1) < 5) {
                        const float s0z = (g.slot_count > 0) ? g.slots[0].z : 0.0f;
                        char buf[192];
                        std::snprintf(buf, sizeof(buf),
                            "[LEONIDA] SLOT1_DUP_SUPPRESS(g#%zu): game_pos=(%.2f, %.2f, %.2f) slot1_z=%.2f dz=%+.2f",
                            gi, pt[0], pt[1], pt[2], s0z, pt[2] - s0z);
                        log_info(buf);
                    }
                    if (ctx->ret) *static_cast<uint64_t*>(ctx->ret) = 0ULL;
                    return;
                }
            }
        }
    }
    orig_blip_add_coords(ctx);
}

void detour_inner_pausemap(const float* coords, float radius, uint8_t p2) {
    g_last_pausemap_ms.store(now_ms(), std::memory_order_relaxed);
    orig_inner_pausemap(coords, radius, p2);
}

void detour_goal_ctx_wrap(ScrNativeCtx* ctx) {
    const uint32_t goal_hash = (ctx && ctx->arg_count > 0 && ctx->args) ? static_cast<uint32_t>(ctx->args[0]) : 0u;
    orig_goal_ctx_wrap(ctx);
    if (goal_hash == kPausemapGoalCtx && has_inner_pm && orig_inner_pausemap) {
        const int64_t now    = now_ms();
        const int64_t pmAge  = (g_last_pausemap_ms.load() > 0) ? (now - g_last_pausemap_ms.load()) : 999999;
        const int64_t gAge   = (g_last_touched_ms.load()  > 0) ? (now - g_last_touched_ms.load())  : 999999;
        const int32_t gi     = g_last_touched_garage.load(std::memory_order_relaxed);
        if (pmAge > 800 && gAge < 60000 && gi >= 0 && static_cast<size_t>(gi) < leonida::kGarageCount) {
            const auto& g = leonida::kGarages[static_cast<size_t>(gi)];
            alignas(16) const float focus[4] = { g.cx, g.cy, g.cz, 0.0f };
            orig_inner_pausemap(focus, 250.0f, 1u);
            if (cnt_goal_log.fetch_add(1) < 12) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "[LEONIDA] HARITADA_GOR odaklandi -> %s", g.name);
                log_info(buf);
            }
        }
    }
}

std::atomic<int> cnt_val_fail_log{0};

int32_t detour_validate_list(int32_t inv_id, uintptr_t item_list) {
    const int32_t res = orig_validate_list(inv_id, item_list);
    if (res != 0) {
        bool near_any = false;
        for (size_t gi = 0; gi < leonida::kGarageCount; ++gi) {
            if (g_rt[gi].zone_mask.load(std::memory_order_relaxed) != 0u) { near_any = true; break; }
        }
        if (near_any && cnt_val_fail_log.fetch_add(1) < 20) {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "[LEONIDA] VALIDATE_FAIL inv=%d res=0x%08X",
                inv_id, static_cast<uint32_t>(res));
            log_info(buf);
        }
    }
    return res;
}
int32_t detour_commit_items(int32_t inv_id, const uint64_t* handle_ptr) { return orig_commit_items(inv_id, handle_ptr); }

void cleanup_hooks(const vise_host_api_v1* host) noexcept {
    if (!host || !host->unregister_hook) return;
    auto unreg = [&](bool& flg, vise_handle_t& h) { if (flg) { host->unregister_hook(host->ctx, h); flg = false; } };
    unreg(has_attach_blip_loc,     h_attach_blip_loc);
    unreg(has_blip_add_coords,     h_blip_add_coords);
    unreg(has_set_blip_sprite,     h_set_blip_sprite);
    unreg(has_blip_set_style,      h_blip_set_style);
    unreg(has_try_get_loc_name,    h_try_get_loc_name);
    unreg(has_try_get_loc_coords,  h_try_get_loc_coords);
    unreg(has_get_group_members,   h_get_group_members);
    unreg(has_try_get_loc_cnt,     h_try_get_loc_cnt);
    unreg(has_try_get_loc_entries, h_try_get_loc_entries);
    unreg(has_get_lot_index,       h_get_lot_index);
    unreg(has_is_state_flag_set,   h_is_state_flag_set);
    unreg(has_clear_state_flag,    h_clear_state_flag);
    unreg(has_set_state_flag,      h_set_state_flag);
    unreg(has_get_state_flags,     h_get_state_flags);
    unreg(has_get_hash_loc_type,   h_get_hash_loc_type);
    unreg(has_is_of_loc_type,      h_is_of_loc_type);
    unreg(has_get_special_type,    h_get_special_type);
    unreg(has_try_get_zone_cat,    h_try_get_zone_cat);
    unreg(has_try_get_loc_cat,     h_try_get_loc_cat);
    unreg(has_try_get_zone_disp,   h_try_get_zone_disp);
    unreg(has_try_get_loc_disp,    h_try_get_loc_disp);
    unreg(has_get_or_create_blip,  h_get_or_create_blip);
    unreg(has_get_blip_name_slot,  h_get_blip_name_slot);
    unreg(has_find_blip_loc_idx,   h_find_blip_loc_idx);
    unreg(has_find_blip_loc,       h_find_blip_loc);
    unreg(has_get_event_data,      h_get_event_data);
    unreg(has_dequeue_events,      h_dequeue_events);
    unreg(has_point_in_area,       h_point_in_area);
    unreg(has_area_pos,            h_area_pos);
    unreg(has_area_from_hash,      h_area_from_hash);
    unreg(has_owner_chars,         h_owner_chars);
    unreg(has_cur_estates_char,    h_cur_estates_char);
    unreg(has_cur_estates,         h_cur_estates);
    unreg(has_estate_cb,           h_estate_cb);
    unreg(has_commit,              h_commit);
    unreg(has_validate,            h_validate);
    unreg(has_enum_owned_estates,  h_enum_owned_estates);
    unreg(has_owned_items,         h_owned_items);
    unreg(has_blip_text,           h_blip_text);
    unreg(has_assigned_slot,       h_assigned_slot);
    unreg(has_inner_pm,            h_inner_pm);
    unreg(has_goal_ctx,            h_goal_ctx);
    unreg(has_anchor,              h_anchor);
    unreg(has_set_disc,            h_set_disc);
    unreg(has_is_disc,             h_is_disc);
    unreg(has_inv_unl,             h_inv_unl);
    unreg(has_visible,             h_visible);
    unreg(has_unlocked,            h_unlocked);
    unreg(has_flag_set,            h_flag_set);
}

template <typename Fn>
bool try_hook(const vise::Host& api, const char* label, uint64_t rva, Fn* detour,
              Fn** orig, vise_handle_t* handle, const std::array<uint8_t, 16>& exp) {
    if (const auto s = api.register_hook(rva, detour, orig, handle, std::span<const uint8_t>(exp)); s != VISE_OK) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[LEONIDA] UYARI: hook %s basarisiz (err=%d)", label, static_cast<int>(s));
        api.log(VISE_LOG_ERROR, buf);
        return false;
    }
    return true;
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    const vise::Host api(host);
    if (const auto status = api.check(); status != VISE_OK) return status;
    if (session) return VISE_ERR_ALREADY_REGISTERED;
    if (!api.has_hooks()) return VISE_ERR_NOT_SUPPORTED;
    if (const auto status = vise::fill_info(info, "LeonidaGarages", "1.1.0", "MBeratAY"); status != VISE_OK) return status;

    has_flag_set = try_hook(api, "FLAG_SET",    kRvaUnlockFlagSet, detour_flag_set, &orig_flag_set, &h_flag_set, kExpFlagSet);
    has_unlocked = try_hook(api, "IS_UNLOCKED", kRvaIsUnlocked,    detour_unlocked, &orig_unlocked, &h_unlocked, kExpUnlocked);
    has_visible  = try_hook(api, "IS_VISIBLE",  kRvaIsVisible,     detour_visible,  &orig_visible,  &h_visible,  kExpVisible);
    if (!has_flag_set || !has_unlocked || !has_visible) { cleanup_hooks(host); return VISE_ERR_NOT_SUPPORTED; }

    has_inv_unl             = try_hook(api, "INV_UNLOCK_CHECK",    kRvaInvUnlockCheck,        detour_inv_unlock_check,        &orig_inv_unlock_check,    &h_inv_unl,             kExpInvUnlockCheck);
    has_is_disc             = try_hook(api, "IS_DISCOVERED",       kRvaIsDiscovered,          detour_is_discovered,           &orig_is_discovered,       &h_is_disc,             kExpIsDiscovered);
    has_set_disc            = try_hook(api, "SET_DISCOVERED",      kRvaSetDiscovered,         detour_set_discovered,          &orig_set_discovered,      &h_set_disc,            kExpSetDiscovered);
    has_anchor              = try_hook(api, "ANCHOR_COORDS_WRAP",  kRvaWrapAnchorCoords,      detour_anchor_wrap,             &orig_anchor_wrap,         &h_anchor,              kExpWrapAnchorCoords);
    has_goal_ctx            = try_hook(api, "ACTIVATE_GOAL_CTX",   kRvaWrapActivateGoalCtx,   detour_goal_ctx_wrap,           &orig_goal_ctx_wrap,       &h_goal_ctx,            kExpWrapActivateGoalCtx);
    has_inner_pm            = try_hook(api, "INNER_SET_PAUSEMAP",  kRvaInnerSetPausemap,      detour_inner_pausemap,          &orig_inner_pausemap,      &h_inner_pm,            kExpInnerSetPausemap);
    has_assigned_slot       = try_hook(api, "ASSIGNED_SLOT_ID",    kRvaWrapAssignedSlot,      detour_assigned_slot_wrap,      &orig_assigned_slot,       &h_assigned_slot,       kExpWrapAssignedSlot);
    has_blip_text           = try_hook(api, "BLIP_SET_TEXT",       kRvaWrapBlipSetText,       detour_blip_set_text_wrap,      &orig_blip_set_text,       &h_blip_text,           kExpWrapBlipSetText);
    has_owned_items         = try_hook(api, "OWNED_ITEMS",         kRvaWrapOwnedItems,        detour_owned_items_wrap,        &orig_owned_items,         &h_owned_items,         kExpWrapOwnedItems);
    has_enum_owned_estates  = try_hook(api, "ENUM_OWNED_ESTATES",  kRvaEnumOwnedEstates,      detour_enum_owned_estates,      &orig_enum_owned_estates,  &h_enum_owned_estates,  kExpEnumOwnedEstates);
    has_validate            = try_hook(api, "VALIDATE_ITEM_LIST",  kRvaValidateItemList,      detour_validate_list,           &orig_validate_list,       &h_validate,            kExpValidateItemList);
    has_commit              = try_hook(api, "COMMIT_ITEMS",        kRvaCommitItems,           detour_commit_items,            &orig_commit_items,        &h_commit,              kExpCommitItems);
    has_estate_cb           = try_hook(api, "ESTATE_CB",           kRvaEstateCb,              detour_estate_cb,               &orig_estate_cb,           &h_estate_cb,           kExpEstateCb);
    has_cur_estates         = try_hook(api, "CUR_OWNED_ESTATES",   kRvaWrapCurOwnedEstates,   detour_cur_owned_estates_wrap,  &orig_cur_estates,         &h_cur_estates,         kExpWrapCurOwnedEstates);
    has_cur_estates_char    = try_hook(api, "CUR_OWNED_FOR_CHAR",  kRvaWrapCurOwnedForChar,   detour_cur_owned_for_char_wrap, &orig_cur_estates_char,    &h_cur_estates_char,    kExpWrapCurOwnedForChar);
    has_owner_chars         = try_hook(api, "OWNER_CHARS",         kRvaWrapOwnerChars,        detour_owner_chars_wrap,        &orig_owner_chars,         &h_owner_chars,         kExpWrapOwnerChars);
    has_area_from_hash      = try_hook(api, "AREA_FROM_HASH",      kRvaWrapAreaFromHash,      detour_area_from_hash_wrap,     &orig_area_from_hash,      &h_area_from_hash,      kExpWrapAreaFromHash);
    has_area_pos            = try_hook(api, "AREA_POS",            kRvaWrapAreaPos,           detour_area_pos_wrap,           &orig_area_pos,            &h_area_pos,            kExpWrapAreaPos);
    has_point_in_area       = try_hook(api, "POINT_IN_AREA",       kRvaWrapPointInArea,       detour_point_in_area_wrap,      &orig_point_in_area,       &h_point_in_area,       kExpWrapPointInArea);
    has_dequeue_events      = try_hook(api, "DEQUEUE_EVENTS",      kRvaWrapDequeueEvents,     detour_dequeue_events_wrap,     &orig_dequeue_events,      &h_dequeue_events,      kExpWrapDequeueEvents);
    has_get_event_data      = try_hook(api, "GET_EVENT_DATA",      kRvaWrapGetEventData,      detour_get_event_data_wrap,     &orig_get_event_data,      &h_get_event_data,      kExpWrapGetEventData);
    has_find_blip_loc       = try_hook(api, "FIND_BLIP_LOC",       kRvaWrapFindBlipLoc,       detour_find_blip_loc_wrap,      &orig_find_blip_loc,       &h_find_blip_loc,       kExpWrapFindBlipLoc);
    has_find_blip_loc_idx   = try_hook(api, "FIND_BLIP_LOC_IDX",   kRvaWrapFindBlipLocIdx,    detour_find_blip_loc_idx_wrap,  &orig_find_blip_loc_idx,   &h_find_blip_loc_idx,   kExpWrapFindBlipLocIdx);
    has_get_blip_name_slot  = try_hook(api, "GET_BLIP_NAME_SLOT",  kRvaWrapGetBlipNameSlot,   detour_get_blip_name_slot_wrap, &orig_get_blip_name_slot,  &h_get_blip_name_slot,  kExpWrapGetBlipNameSlot);
    has_get_or_create_blip  = try_hook(api, "GET_OR_CREATE_BLIP",  kRvaWrapGetOrCreateBlip,   detour_get_or_create_blip_wrap, &orig_get_or_create_blip,  &h_get_or_create_blip,  kExpWrapGetOrCreateBlip);
    has_try_get_loc_disp    = try_hook(api, "TRY_GET_LOC_DISP",    kRvaWrapTryGetLocDisp,     detour_try_get_loc_disp_wrap,   &orig_try_get_loc_disp,    &h_try_get_loc_disp,    kExpWrapTryGetLocDisp);
    has_try_get_zone_disp   = try_hook(api, "TRY_GET_ZONE_DISP",   kRvaWrapTryGetZoneDisp,    detour_try_get_zone_disp_wrap,  &orig_try_get_zone_disp,   &h_try_get_zone_disp,   kExpWrapTryGetZoneDisp);
    has_try_get_loc_cat     = try_hook(api, "TRY_GET_LOC_CAT",     kRvaWrapTryGetLocCat,      detour_try_get_loc_cat_wrap,    &orig_try_get_loc_cat,     &h_try_get_loc_cat,     kExpWrapTryGetLocCat);
    has_try_get_zone_cat    = try_hook(api, "TRY_GET_ZONE_CAT",    kRvaWrapTryGetZoneCat,     detour_try_get_zone_cat_wrap,   &orig_try_get_zone_cat,    &h_try_get_zone_cat,    kExpWrapTryGetZoneCat);
    has_get_special_type    = try_hook(api, "GET_SPECIAL_TYPE",    kRvaWrapGetSpecialType,    detour_get_special_type_wrap,   &orig_get_special_type,    &h_get_special_type,    kExpWrapGetSpecialType);
    has_is_of_loc_type      = try_hook(api, "IS_OF_LOC_TYPE",      kRvaWrapIsOfLocType,       detour_is_of_loc_type_wrap,     &orig_is_of_loc_type,      &h_is_of_loc_type,      kExpWrapIsOfLocType);
    has_get_hash_loc_type   = try_hook(api, "GET_HASH_LOC_TYPE",   kRvaWrapGetHashLocType,    detour_get_hash_loc_type_wrap,  &orig_get_hash_loc_type,   &h_get_hash_loc_type,   kExpWrapGetHashLocType);
    has_get_state_flags     = try_hook(api, "GET_STATE_FLAGS",     kRvaWrapGetStateFlags,     detour_get_state_flags_wrap,    &orig_get_state_flags,     &h_get_state_flags,     kExpWrapGetStateFlags);
    has_set_state_flag      = try_hook(api, "SET_STATE_FLAG",      kRvaWrapSetStateFlag,      detour_set_state_flag_wrap,     &orig_set_state_flag,      &h_set_state_flag,      kExpWrapSetStateFlag);
    has_clear_state_flag    = try_hook(api, "CLEAR_STATE_FLAG",    kRvaWrapClearStateFlag,    detour_clear_state_flag_wrap,   &orig_clear_state_flag,    &h_clear_state_flag,    kExpWrapClearStateFlag);
    has_is_state_flag_set   = try_hook(api, "IS_STATE_FLAG_SET",   kRvaWrapIsStateFlagSet,    detour_is_state_flag_set_wrap,  &orig_is_state_flag_set,   &h_is_state_flag_set,   kExpWrapIsStateFlagSet);
    has_get_lot_index       = try_hook(api, "GET_LOT_INDEX",       kRvaWrapGetLotIndexEstate, detour_get_lot_index_wrap,      &orig_get_lot_index,       &h_get_lot_index,       kExpWrapGetLotIndexEstate);
    has_try_get_loc_entries = try_hook(api, "TRY_GET_LOC_ENTRIES", kRvaWrapTryGetLocEntries,  detour_try_get_loc_entries_wrap,&orig_try_get_loc_entries, &h_try_get_loc_entries, kExpWrapTryGetLocEntries);
    has_try_get_loc_cnt     = try_hook(api, "TRY_GET_LOC_CNT",     kRvaWrapTryGetLocEntryCnt, detour_try_get_loc_cnt_wrap,    &orig_try_get_loc_cnt,     &h_try_get_loc_cnt,     kExpWrapTryGetLocEntryCnt);
    has_get_group_members   = try_hook(api, "GET_GROUP_MEMBERS",   kRvaWrapGetGroupMembers,   detour_get_group_members_wrap,  &orig_get_group_members,   &h_get_group_members,   kExpWrapGetGroupMembers);
    has_try_get_loc_coords  = try_hook(api, "TRY_GET_LOC_COORDS",  kRvaWrapTryGetLocCoords,   detour_try_get_loc_coords_wrap, &orig_try_get_loc_coords,  &h_try_get_loc_coords,  kExpWrapTryGetLocCoords);
    has_try_get_loc_name    = try_hook(api, "TRY_GET_LOC_NAME",    kRvaWrapTryGetLocName,     detour_try_get_loc_name_wrap,   &orig_try_get_loc_name,    &h_try_get_loc_name,    kExpWrapTryGetLocName);
    has_blip_set_style      = try_hook(api, "BLIP_SET_STYLE",      kRvaWrapBlipSetStyle,      detour_blip_set_style_wrap,     &orig_blip_set_style,      &h_blip_set_style,      kExpWrapBlipSetStyle);
    has_set_blip_sprite     = try_hook(api, "SET_BLIP_SPRITE",     kRvaWrapSetBlipSprite,     detour_set_blip_sprite_wrap,    &orig_set_blip_sprite,     &h_set_blip_sprite,     kExpWrapSetBlipSprite);
    has_attach_blip_loc     = try_hook(api, "ATTACH_BLIP_TO_LOC",  kRvaWrapAttachBlipLoc,     detour_attach_blip_loc_wrap,    &orig_attach_blip_loc,     &h_attach_blip_loc,     kExpWrapAttachBlipLoc);
    has_blip_add_coords     = try_hook(api, "BLIP_ADD_COORDS",     kRvaWrapBlipAddCoords,     detour_blip_add_coords_wrap,    &orig_blip_add_coords,     &h_blip_add_coords,     kExpWrapBlipAddCoords);

    session = api;
    int total_slots = 0;
    for (const auto& g : leonida::kGarages) total_slots += g.slot_count;

    char msg[280];
    std::snprintf(msg, sizeof(msg),
        "[LEONIDA] v1.1.0 aktif (%zu garaj, %d toplam slot) | enum=%d area=%d/%d/%d ev=%d/%d | card=%d/%d/%d/%d lot=%d | legend=%d/%d/%d/%d/%d | guard=%d/%d sdisc=%d pblk=%d",
        leonida::kGarageCount, total_slots,
        has_enum_owned_estates?1:0,
        has_area_from_hash?1:0, has_area_pos?1:0, has_point_in_area?1:0,
        has_dequeue_events?1:0, has_get_event_data?1:0,
        has_find_blip_loc?1:0, has_try_get_loc_disp?1:0, has_get_state_flags?1:0, has_get_hash_loc_type?1:0,
        has_get_lot_index?1:0,
        has_try_get_loc_entries?1:0, has_try_get_loc_cnt?1:0, has_get_group_members?1:0,
        has_try_get_loc_coords?1:0, has_try_get_loc_name?1:0,
        has_blip_set_style?1:0, has_set_blip_sprite?1:0, has_set_disc?1:0, has_blip_add_coords?1:0);
    session.log(VISE_LOG_INFO, msg);
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (session.get() != host) return;
    cleanup_hooks(host);
    session.log(VISE_LOG_INFO, "[LEONIDA] LeonidaGarages v1.1.0 kapatildi");
    session = vise::Host(nullptr);
}
