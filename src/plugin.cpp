#include <vise.hpp>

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

constexpr uint32_t kNewPropHash       = 0x25797658u;
constexpr uint32_t kDonorPropHash     = 0x25797657u;
constexpr uint32_t kNewInnerHash      = 0x204CFC5Bu;
constexpr uint32_t kDonorInnerHash    = 0x204CFC5Au;
constexpr uint32_t kNewReaHash        = 0xB1D2DF12u;
constexpr uint32_t kDonorReaHash      = 0xB1D2DF11u;
constexpr uint32_t kPausemapGoalCtx   = 342560142u;

// Luau -> C++ senkronizasyon isaretleri
constexpr uint32_t kSigOwnedFalse     = 0xB1D2DF1Du;
constexpr uint32_t kSigOwnedTrue      = 0xB1D2DF1Eu;
constexpr int32_t  kSigBlipZoneMask   = -28001;
constexpr int32_t  kSigBlipCharHash   = -28002;
constexpr int32_t  kSigBlipClear      = -28003;
constexpr int32_t  kSigSilentDisc     = -28004;

// Real-estate bolge etiketleri & olay ID
constexpr int32_t  kEventEstateZone   = 1810711807;
constexpr int32_t  kEventEstateGroup  = 0;                                   // f_3b06b6 arayuz 363 -> Grup 0
constexpr uint32_t kTagExtended       = static_cast<uint32_t>(-511675617);   // joaat("extended")
constexpr uint32_t kTagProperty       = static_cast<uint32_t>(-1480791665);  // ana mulk alani
constexpr uint32_t kTagInterior       = static_cast<uint32_t>(560567274);    // joaat("INTERIOR")
constexpr uint32_t kTagGarageIn       = static_cast<uint32_t>(-427779718);   // garaj giris alani
constexpr uint32_t kTagGarageVeh      = static_cast<uint32_t>(-972779169);   // 0xC604915F -> T12555::v10 parktan cikarma

// 5 sanal park kutusu (garages.json 5 slot -> v5.5 _0x2B2A27A2 -> sanal SCRIPT_AREA handle)
constexpr uint32_t kSlotVolBase       = 0x28A00001u;
constexpr int32_t  kSlotHandleBase    = 0x28B00001;
constexpr int      kSlotCount         = 5;

// Ocean Beach Garage 1. kat ic hacmi (5 slot + surus koridoru, vanilla T12555::f_104 uyumlu)
constexpr float kIntMinX = 1633.0f, kIntMaxX = 1671.0f;
constexpr float kIntMinY = 268.0f,  kIntMaxY = 286.5f;
constexpr float kIntMinZ = 6.5f,    kIntMaxZ = 11.5f;

struct SlotPos { float x, y, z; };
constexpr std::array<SlotPos, kSlotCount> kSlotCoords = {{
    { 1637.2798f, 276.3119f, 8.6345f },
    { 1640.9218f, 274.9622f, 8.6348f },
    { 1645.7280f, 273.4408f, 8.6349f },
    { 1649.3280f, 272.4709f, 8.6350f },
    { 1666.7211f, 275.2750f, 8.6354f },
}};

constexpr float kGarageX = 1646.0990f;
constexpr float kGarageY = 282.8635f;
constexpr float kGarageZ = 9.3374f;

// Core unlock / realestate / inventory RVAs
constexpr uint64_t kRvaUnlockFlagSet       = 0x020F4290ULL;
constexpr uint64_t kRvaIsUnlocked          = 0x01500390ULL;
constexpr uint64_t kRvaIsVisible           = 0x044D2510ULL;
constexpr uint64_t kRvaInvUnlockCheck      = 0x02EC3CA0ULL;

constexpr uint64_t kRvaIsDiscovered        = 0x0040F010ULL;
constexpr uint64_t kRvaSetDiscovered       = 0x00410BE0ULL;
constexpr uint64_t kRvaWrapAnchorCoords    = 0x03CD1840ULL;
constexpr uint64_t kRvaWrapActivateGoalCtx = 0x03C04220ULL;
constexpr uint64_t kRvaInnerSetPausemap    = 0x044EDC60ULL;
constexpr uint64_t kRvaWrapAssignedSlot    = 0x03CD0AB0ULL;
constexpr uint64_t kRvaWrapBlipSetText     = 0x044BC690ULL;
constexpr uint64_t kRvaWrapOwnedItems      = 0x0445E730ULL;

constexpr uint64_t kRvaValidateItemList    = 0x03EA0790ULL;
constexpr uint64_t kRvaCommitItems         = 0x03EADBD0ULL;

constexpr uint64_t kRvaWrapCurOwnedEstates = 0x0445DCA0ULL;
constexpr uint64_t kRvaWrapCurOwnedForChar = 0x0445DC50ULL;
constexpr uint64_t kRvaWrapOwnerChars      = 0x0445DF70ULL;
constexpr uint64_t kRvaEstateCb            = 0x04483AC0ULL;

// Sanal SCRIPT_AREA + 1810711807 bolge olayi enjeksiyonu
constexpr uint64_t kRvaWrapAreaFromHash    = 0x03C19880ULL;
constexpr uint64_t kRvaWrapAreaPos         = 0x03C19A50ULL;
constexpr uint64_t kRvaWrapPointInArea     = 0x03C19FE0ULL;
constexpr uint64_t kRvaWrapDequeueEvents   = 0x029CC290ULL;
constexpr uint64_t kRvaWrapGetEventData    = 0x029CC370ULL;

// v0.9.2: Native Pause Map Bilgi Karti (Satilik + Satin Alinmis) + Harita Lejandi
constexpr uint64_t kRvaWrapFindBlipLoc       = 0x03CD0560ULL; // MISC::_FIND_BLIP_LOCATION
constexpr uint64_t kRvaWrapFindBlipLocIdx    = 0x03CD0510ULL; // MISC::_FIND_BLIP_LOCATION_AND_INDEX
constexpr uint64_t kRvaWrapGetBlipNameSlot   = 0x03CD0B10ULL; // MISC::_GET_BLIP_NAME_FOR_LOCATION_SLOT
constexpr uint64_t kRvaWrapGetOrCreateBlip   = 0x03E86B30ULL; // MAP::_GET_OR_CREATE_BLIP_FOR_LOCATION
constexpr uint64_t kRvaWrapTryGetLocDisp     = 0x04509C50ULL; // MISC::_TRY_GET_LOCATION_DISPLAY_INFO
constexpr uint64_t kRvaWrapTryGetZoneDisp    = 0x0450A250ULL; // MISC::_TRY_GET_LOCATION_ZONE_DISPLAY_INFO
constexpr uint64_t kRvaWrapTryGetLocCat      = 0x04509BF0ULL; // MISC::_TRY_GET_LOCATION_CATEGORY
constexpr uint64_t kRvaWrapTryGetZoneCat     = 0x0450A1F0ULL; // MISC::_TRY_GET_LOCATION_ZONE_CATEGORY
constexpr uint64_t kRvaWrapGetSpecialType    = 0x03CD3380ULL; // MISC::_GET_SPECIAL_TYPE_OF_CONTENT_LOCATION
constexpr uint64_t kRvaWrapIsOfLocType       = 0x03CD45C0ULL; // MISC::_IS_OF_LOCATION_TYPE
constexpr uint64_t kRvaWrapGetHashLocType    = 0x03CD2080ULL; // MISC::_GET_HASH_OF_LOCATION_TYPE
constexpr uint64_t kRvaWrapGetStateFlags     = 0x03CD33E0ULL; // MISC::_GET_STATE_FLAGS_OF_CONTENT_LOCATION
constexpr uint64_t kRvaWrapSetStateFlag      = 0x03CD8A00ULL; // MISC::_SET_STATE_FLAG_OF_CONTENT_LOCATION
constexpr uint64_t kRvaWrapClearStateFlag    = 0x03CCE580ULL; // MISC::_CLEAR_STATE_FLAG_OF_CONTENT_LOCATION
constexpr uint64_t kRvaWrapIsStateFlagSet    = 0x03CD4AC0ULL; // MISC::_IS_STATE_FLAG_OF_CONTENT_LOCATION_SET
constexpr uint64_t kRvaWrapGetLotIndexEstate = 0x0445E2F0ULL; // MISC::_GET_LOT_INDEX_OF_ESTATE

// v0.9.3: Harita Lejandi (ARACLAR -> GARAJLAR) kancalari
constexpr uint64_t kRvaWrapTryGetLocEntries  = 0x03E92BA0ULL; // MISC::_TRY_GET_LOCATION_ENTRIES
constexpr uint64_t kRvaWrapTryGetLocEntryCnt = 0x03E92C10ULL; // MISC::_TRY_GET_LOCATION_ENTRY_COUNT
constexpr uint64_t kRvaWrapGetGroupMembers   = 0x03E85960ULL; // MISC::_GET_GROUP_MEMBER_HASHES
constexpr uint64_t kRvaWrapTryGetLocCoords   = 0x03E92B40ULL; // MISC::_TRY_GET_LOCATION_COORDS
constexpr uint64_t kRvaWrapTryGetLocName     = 0x03E92CD0ULL; // MISC::_TRY_GET_LOCATION_NAME_HASH

constexpr uint32_t kCatGaragesMain           = 0xC2AEC813u;   // "Garages" (GARAJLAR ana kategori - owned)
constexpr uint32_t kCatGaragesAlt            = 0xD5DA9DC6u;   // "Garages" (GARAJLAR alt kategori - tumu)
constexpr uint32_t kStoreNBoltHash           = 0xC00677C7u;   // "Store n' Bolt" (kesif senkron/teshis)
constexpr uint32_t kStoreNBoltItem           = 0x4B6DC92Fu;   // "Store n' Bolt" katalog ogesi
constexpr uint32_t kSpriteGarage             = 0x79B23F08u;
constexpr uint32_t kStyleForSale             = 0xE87FC040u;
constexpr uint32_t kStyleOwnedBase           = 0xFA79D23Fu;
constexpr uint32_t kStyleOwnedGarage         = 0x493FE1FEu;
constexpr uint32_t kStyleOwnedAlt            = 0x138641C4u;

// v0.9.4: Blip koruma + harita filtre teshis kancalari
constexpr uint64_t kRvaWrapBlipSetStyle      = 0x044BC630ULL; // MAP::_BLIP_SET_STYLE
constexpr uint64_t kRvaWrapSetBlipSprite     = 0x044C29C0ULL; // MAP::SET_BLIP_SPRITE
constexpr uint64_t kRvaWrapAttachBlipLoc     = 0x044FCB50ULL; // MAP::_ATTACH_BLIP_TO_LOCATION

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
constexpr std::array<uint8_t, 16> kExpValidateItemList     = { 0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0xB8,0x48,0x12,0x00 };
constexpr std::array<uint8_t, 16> kExpCommitItems          = { 0x56,0x57,0x53,0x48,0x81,0xEC,0x00,0x02,0x00,0x00,0x48,0x89,0xD6,0x89,0xCA,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapCurOwnedEstates  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x29,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapCurOwnedForChar  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapOwnerChars       = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpEstateCb             = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0x31,0x48,0x89,0xD7,0x48,0x8B,0x1E };
constexpr std::array<uint8_t, 16> kExpWrapAreaFromHash     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x30,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapAreaPos          = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3E };
constexpr std::array<uint8_t, 16> kExpWrapPointInArea      = { 0x56,0x57,0x48,0x83,0xEC,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x41,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapDequeueEvents    = { 0x56,0x57,0x48,0x83,0xEC,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x44,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetEventData     = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x3B,0x48 };

// v0.9.2 prologlar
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

// v0.9.3 prologlar
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocEntries = { 0x56,0x57,0x53,0x48,0x83,0xEC,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x40 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocEntryCnt= { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapGetGroupMembers  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x2E,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocCoords  = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };
constexpr std::array<uint8_t, 16> kExpWrapTryGetLocName    = { 0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0x00,0x48,0x89,0xCE,0x78,0x35,0x48 };

// v0.9.4 prologlar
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
    uint32_t tag;
    uint32_t entered;
};

struct ActiveZoneEv {
    int32_t  idx;
    uint32_t tag;
    uint32_t entered;
    bool     logged;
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

vise::Host session(nullptr);

UnlockFn*           orig_flag_set         = nullptr;
UnlockFn*           orig_unlocked         = nullptr;
UnlockFn*           orig_visible          = nullptr;
InvUnlockCheckFn*   orig_inv_unlock_check = nullptr;
IsDiscoveredFn*     orig_is_discovered    = nullptr;
SetDiscoveredFn*    orig_set_discovered   = nullptr;
ScrNativeWrapFn*    orig_anchor_wrap      = nullptr;
ScrNativeWrapFn*    orig_goal_ctx_wrap    = nullptr;
InnerSetPausemapFn* orig_inner_pausemap   = nullptr;
ScrNativeWrapFn*    orig_assigned_slot    = nullptr;
ScrNativeWrapFn*    orig_blip_set_text    = nullptr;
ScrNativeWrapFn*    orig_owned_items      = nullptr;
ValidateItemListFn* orig_validate_list    = nullptr;
CommitItemsFn*      orig_commit_items     = nullptr;
ScrNativeWrapFn*    orig_cur_estates      = nullptr;
ScrNativeWrapFn*    orig_cur_estates_char = nullptr;
ScrNativeWrapFn*    orig_owner_chars      = nullptr;
EstateCbFn*         orig_estate_cb        = nullptr;
ScrNativeWrapFn*    orig_area_from_hash   = nullptr;
ScrNativeWrapFn*    orig_area_pos         = nullptr;
ScrNativeWrapFn*    orig_point_in_area    = nullptr;
ScrNativeWrapFn*    orig_dequeue_events   = nullptr;
ScrNativeWrapFn*    orig_get_event_data   = nullptr;

// v0.9.2 orig ptrs
ScrNativeWrapFn*    orig_find_blip_loc      = nullptr;
ScrNativeWrapFn*    orig_find_blip_loc_idx  = nullptr;
ScrNativeWrapFn*    orig_get_blip_name_slot = nullptr;
ScrNativeWrapFn*    orig_get_or_create_blip = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_disp   = nullptr;
ScrNativeWrapFn*    orig_try_get_zone_disp  = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_cat    = nullptr;
ScrNativeWrapFn*    orig_try_get_zone_cat   = nullptr;
ScrNativeWrapFn*    orig_get_special_type   = nullptr;
ScrNativeWrapFn*    orig_is_of_loc_type     = nullptr;
ScrNativeWrapFn*    orig_get_hash_loc_type  = nullptr;
ScrNativeWrapFn*    orig_get_state_flags    = nullptr;
ScrNativeWrapFn*    orig_set_state_flag     = nullptr;
ScrNativeWrapFn*    orig_clear_state_flag   = nullptr;
ScrNativeWrapFn*    orig_is_state_flag_set  = nullptr;
ScrNativeWrapFn*    orig_get_lot_index      = nullptr;

// v0.9.3 orig ptrs
ScrNativeWrapFn*    orig_try_get_loc_entries = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_cnt     = nullptr;
ScrNativeWrapFn*    orig_get_group_members   = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_coords  = nullptr;
ScrNativeWrapFn*    orig_try_get_loc_name    = nullptr;

// v0.9.4 orig ptrs
ScrNativeWrapFn*    orig_blip_set_style      = nullptr;
ScrNativeWrapFn*    orig_set_blip_sprite     = nullptr;
ScrNativeWrapFn*    orig_attach_blip_loc     = nullptr;

vise_handle_t h_flag_set{}, h_unlocked{}, h_visible{}, h_inv_unl{};
vise_handle_t h_is_disc{}, h_set_disc{}, h_anchor{}, h_goal_ctx{}, h_inner_pm{};
vise_handle_t h_assigned_slot{}, h_blip_text{}, h_owned_items{};
vise_handle_t h_validate{}, h_commit{};
vise_handle_t h_cur_estates{}, h_cur_estates_char{}, h_owner_chars{}, h_estate_cb{};
vise_handle_t h_area_from_hash{}, h_area_pos{}, h_point_in_area{};
vise_handle_t h_dequeue_events{}, h_get_event_data{};

vise_handle_t h_find_blip_loc{}, h_find_blip_loc_idx{}, h_get_blip_name_slot{}, h_get_or_create_blip{};
vise_handle_t h_try_get_loc_disp{}, h_try_get_zone_disp{}, h_try_get_loc_cat{}, h_try_get_zone_cat{};
vise_handle_t h_get_special_type{}, h_is_of_loc_type{}, h_get_hash_loc_type{};
vise_handle_t h_get_state_flags{}, h_set_state_flag{}, h_clear_state_flag{}, h_is_state_flag_set{}, h_get_lot_index{};
vise_handle_t h_try_get_loc_entries{}, h_try_get_loc_cnt{}, h_get_group_members{}, h_try_get_loc_coords{}, h_try_get_loc_name{};
vise_handle_t h_blip_set_style{}, h_set_blip_sprite{}, h_attach_blip_loc{};

bool has_flag_set = false, has_unlocked = false, has_visible = false, has_inv_unl = false;
bool has_is_disc = false, has_set_disc = false, has_anchor = false, has_goal_ctx = false, has_inner_pm = false;
bool has_assigned_slot = false, has_blip_text = false, has_owned_items = false;
bool has_validate = false, has_commit = false;
bool has_cur_estates = false, has_cur_estates_char = false, has_owner_chars = false, has_estate_cb = false;
bool has_area_from_hash = false, has_area_pos = false, has_point_in_area = false;
bool has_dequeue_events = false, has_get_event_data = false;

bool has_find_blip_loc = false, has_find_blip_loc_idx = false, has_get_blip_name_slot = false, has_get_or_create_blip = false;
bool has_try_get_loc_disp = false, has_try_get_zone_disp = false, has_try_get_loc_cat = false, has_try_get_zone_cat = false;
bool has_get_special_type = false, has_is_of_loc_type = false, has_get_hash_loc_type = false;
bool has_get_state_flags = false, has_set_state_flag = false, has_clear_state_flag = false, has_is_state_flag_set = false, has_get_lot_index = false;
bool has_try_get_loc_entries = false, has_try_get_loc_cnt = false, has_get_group_members = false, has_try_get_loc_coords = false, has_try_get_loc_name = false;
bool has_blip_set_style = false, has_set_blip_sprite = false, has_attach_blip_loc = false;

// Harita Lejandi (ARACLAR -> GARAJLAR) dinamik kopya halka tamponu
constexpr size_t kLegendRingSize = 4;
constexpr size_t kLegendMaxEntries = 128;
alignas(16) uint8_t g_legend_bufs[kLegendRingSize][kLegendMaxEntries * 32] = {};
std::atomic<uint32_t> g_legend_ring{0};
std::array<std::atomic<uint32_t>, 4> g_garage_legend_cats{};

std::atomic<int64_t>  g_last_pausemap_ms{0};
std::atomic<int64_t>  g_last_g28_ms{0};
std::atomic<int32_t>  g_ocean_blip_id{0};
std::atomic<bool>     g_ocean_owned{false};
std::atomic<uint32_t> g_ocean_zone_mask{0};
std::atomic<uint32_t> g_player_char_hash{0};
std::atomic<uint32_t> g_sample_owned_estate{0};
std::atomic<uint32_t> g_ocean_state_flags{0};
std::atomic<int32_t>  g_ocean_free_spots{-1}; // 0xFF = dolu (0 bos), 1..5 = bos slot sayisi

std::mutex g_ev_mtx;
std::array<PendingZoneEv, 64> g_ev_queue{};
size_t g_ev_head = 0, g_ev_tail = 0, g_ev_count = 0;

constexpr size_t kMaxActiveBatch = 16;
std::array<ActiveZoneEv, kMaxActiveBatch> g_active_batch{};
size_t g_active_ev_count = 0;

std::atomic<int> cnt_disc_log{0}, cnt_goal_log{0};
std::atomic<int> cnt_cur_est_log{0}, cnt_owner_char_log{0};
std::atomic<int> cnt_area_log{0}, cnt_ev_log{0};
std::atomic<int> cnt_find_blip_log{0}, cnt_disp_log{0}, cnt_lot_log{0}, cnt_legend_log{0};
std::atomic<int> cnt_entries_log{0}, cnt_grp_log{0}, cnt_blip_guard_log{0}, cnt_attach_log{0};
std::atomic<uint32_t> g_silent_disc_target{0};
std::atomic<uint32_t> g_entries_state_logged{0};

int64_t now_ms() noexcept {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void log_info(const char* msg) noexcept {
    if (session) session.log(VISE_LOG_INFO, msg);
}

void enqueue_zone_ev(uint32_t tag, uint32_t entered) noexcept {
    std::lock_guard<std::mutex> lk(g_ev_mtx);
    if (g_ev_count >= g_ev_queue.size()) {
        g_ev_head = (g_ev_head + 1) % g_ev_queue.size();
        --g_ev_count;
    }
    g_ev_queue[g_ev_tail] = PendingZoneEv{ tag, entered };
    g_ev_tail = (g_ev_tail + 1) % g_ev_queue.size();
    ++g_ev_count;
}

void clear_zone_ev_queue() noexcept {
    std::lock_guard<std::mutex> lk(g_ev_mtx);
    g_ev_head = g_ev_tail = g_ev_count = 0;
    g_active_ev_count = 0;
}

inline uint32_t remap_hash(uint32_t hash) noexcept {
    if (hash == kNewPropHash)  return kDonorPropHash;
    if (hash == kNewInnerHash) return kDonorInnerHash;
    return hash;
}

inline void touch_g28_if_match(uint32_t hash) noexcept {
    if (hash == kNewPropHash || hash == kNewInnerHash || hash == kNewReaHash) {
        g_last_g28_ms.store(now_ms(), std::memory_order_relaxed);
    }
}

inline uint32_t compute_ocean_state_flags() noexcept {
    uint32_t flags = g_ocean_state_flags.load(std::memory_order_relaxed);
    if (g_ocean_owned.load(std::memory_order_relaxed)) {
        flags |= (1u << 7);       // 128 = OWNED (resmi discovery bit 7)
        const int32_t free_sp = g_ocean_free_spots.load(std::memory_order_relaxed);
        if (free_sp == 0xFF) {
            flags |= (1u << 12);  // 4096 = "Otopark Dolu"
        } else if (free_sp >= 1 && free_sp <= kSlotCount) {
            flags &= ~(1u << 12);
        }
    } else {
        flags &= ~(1u << 7);
        flags &= ~(1u << 12);
    }
    return flags;
}

uint8_t detour_estate_cb(void* box, const void* elem) { return orig_estate_cb(box, elem); }
uint8_t detour_flag_set(uint32_t hash, uint32_t arg1) { touch_g28_if_match(hash); return orig_flag_set(remap_hash(hash), arg1); }
uint8_t detour_unlocked(uint32_t hash, uint32_t arg1) { touch_g28_if_match(hash); return orig_unlocked(remap_hash(hash), arg1); }
uint8_t detour_visible(uint32_t hash, uint32_t arg1)  { touch_g28_if_match(hash); return orig_visible(remap_hash(hash), arg1); }

uint8_t detour_inv_unlock_check(uint32_t item_hash, const uint8_t* flag_ptr, void* ctx) {
    if (item_hash == kNewPropHash || item_hash == kNewInnerHash) {
        g_last_g28_ms.store(now_ms(), std::memory_order_relaxed);
        orig_inv_unlock_check(remap_hash(item_hash), flag_ptr, ctx);
        return 1u;
    }
    return orig_inv_unlock_check(item_hash, flag_ptr, ctx);
}

uint8_t detour_is_discovered(uint32_t loc_hash) {
    if (loc_hash == kNewReaHash) {
        g_last_g28_ms.store(now_ms(), std::memory_order_relaxed);
        if (cnt_disc_log.fetch_add(1) < 4) log_info("[GARAJ28] IS_DISCOVERED(0xB1D2DF12) -> true");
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
    if (loc_hash == kNewReaHash && ret_ptr) {
        g_last_g28_ms.store(now_ms(), std::memory_order_relaxed);
        float* out = static_cast<float*>(ret_ptr);
        out[0] = kGarageX; out[1] = kGarageY; out[2] = kGarageZ; out[3] = 0.0f;
    }
}

void detour_blip_set_text_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int32_t  blip_id   = static_cast<int32_t>(ctx->args[0]);
        const uint32_t text_hash = static_cast<uint32_t>(ctx->args[1]);
        if (blip_id == 0 && (text_hash == kSigOwnedFalse || text_hash == kSigOwnedTrue)) {
            const bool nowOwned = (text_hash == kSigOwnedTrue);
            const bool wasOwned = g_ocean_owned.exchange(nowOwned, std::memory_order_relaxed);
            if (!wasOwned && nowOwned) {
                const uint32_t m = g_ocean_zone_mask.load(std::memory_order_relaxed);
                if (m & 1u) enqueue_zone_ev(kTagExtended, 1u);
                if (m & 2u) enqueue_zone_ev(kTagProperty, 1u);
                if (m & 4u) {
                    enqueue_zone_ev(kTagInterior,  1u);
                    enqueue_zone_ev(kTagGarageIn,  1u);
                    enqueue_zone_ev(kTagGarageVeh, 1u);
                }
            } else if (wasOwned && !nowOwned) {
                clear_zone_ev_queue();
                g_ocean_state_flags.store(0u, std::memory_order_relaxed);
                g_ocean_free_spots.store(-1, std::memory_order_relaxed);
            }
            return;
        }
        if (blip_id == kSigBlipZoneMask) {
            const uint32_t prev = g_ocean_zone_mask.exchange(text_hash, std::memory_order_relaxed);
            if (prev != text_hash) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[GARAJ28] ZONE_MASK: %u -> %u", prev, text_hash);
                log_info(buf);
                if (g_ocean_owned.load(std::memory_order_relaxed)) {
                    const uint32_t enteredBits = text_hash & ~prev;
                    const uint32_t exitedBits  = prev & ~text_hash;
                    if (enteredBits & 1u) enqueue_zone_ev(kTagExtended, 1u);
                    if (enteredBits & 2u) enqueue_zone_ev(kTagProperty, 1u);
                    if (enteredBits & 4u) {
                        enqueue_zone_ev(kTagInterior,  1u);
                        enqueue_zone_ev(kTagGarageIn,  1u);
                        enqueue_zone_ev(kTagGarageVeh, 1u);
                    }
                    if (exitedBits & 4u) {
                        enqueue_zone_ev(kTagGarageVeh, 0u);
                        enqueue_zone_ev(kTagGarageIn,  0u);
                        enqueue_zone_ev(kTagInterior,  0u);
                    }
                    if (exitedBits & 2u) enqueue_zone_ev(kTagProperty, 0u);
                    if (exitedBits & 1u) enqueue_zone_ev(kTagExtended, 0u);
                }
            }
            return;
        }
        if (blip_id == kSigBlipCharHash && text_hash != 0) {
            const uint32_t prev = g_player_char_hash.exchange(text_hash, std::memory_order_relaxed);
            if (prev != text_hash) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[GARAJ28] PLAYER_CHAR_HASH -> 0x%08X", text_hash);
                log_info(buf);
            }
            return;
        }
        if (blip_id == kSigBlipClear) {
            g_ocean_blip_id.store(0, std::memory_order_relaxed);
            return;
        }
        if (blip_id == kSigSilentDisc) {
            g_silent_disc_target.store(text_hash, std::memory_order_relaxed);
            return;
        }
        if (text_hash == kNewReaHash && blip_id > 0) {
            g_ocean_blip_id.store(blip_id, std::memory_order_relaxed);
            char buf[128];
            std::snprintf(buf, sizeof(buf), "[GARAJ28] BLIP_ID yakalandi -> %d", blip_id);
            log_info(buf);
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
    if (loc_hash == kNewReaHash && ret_ptr) {
        g_last_g28_ms.store(now_ms(), std::memory_order_relaxed);
        const int32_t blip_id = g_ocean_blip_id.load(std::memory_order_relaxed);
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
    const uint32_t len = w[2], cap = w[3], elem_sz = w[4];
    if (elem_sz != 4u || cap > 4096u) return;

    uint32_t* elems = reinterpret_cast<uint32_t*>(arr + 0x28);
    for (uint32_t i = 0; i < len; ++i) {
        if (elems[i] != 0u && elems[i] != kNewReaHash) {
            g_sample_owned_estate.store(elems[i], std::memory_order_relaxed);
            break;
        }
    }
    if (!g_ocean_owned.load(std::memory_order_relaxed) || len >= cap) return;
    for (uint32_t i = 0; i < len; ++i) if (elems[i] == kNewReaHash) return;
    elems[len] = kNewReaHash;
    w[2] = len + 1u;
}

void push_estate_tag(uintptr_t& arr, uint32_t tag_hash) noexcept {
    if (arr <= 0x10000ULL || !has_estate_cb || !orig_estate_cb) return;
    const uint32_t* w = reinterpret_cast<const uint32_t*>(arr);
    const uint32_t len = w[2], elem_sz = w[4];
    if (elem_sz < 12u || elem_sz > 64u || len > 256u) return;
    for (uint32_t i = 0; i < len; ++i) {
        const uint32_t* e = reinterpret_cast<const uint32_t*>(arr + 0x28 + static_cast<size_t>(i) * elem_sz);
        if (e[0] == kNewReaHash && e[1] == tag_hash) return;
    }
    alignas(16) uint32_t entry[16] = {};
    entry[0] = kNewReaHash; entry[1] = tag_hash; entry[2] = 0u;
    uintptr_t* pArr = &arr;
    orig_estate_cb(&pArr, entry);
}

void inject_cur_estates(void* ret_ptr) noexcept {
    if (!ret_ptr || !has_estate_cb || !orig_estate_cb) return;
    if (!g_ocean_owned.load(std::memory_order_relaxed)) return;
    const uint32_t mask = g_ocean_zone_mask.load(std::memory_order_relaxed);
    if (mask == 0u) return;

    uintptr_t arr = *static_cast<uintptr_t*>(ret_ptr);
    if (arr <= 0x10000ULL) return;
    const uint32_t orig_len = reinterpret_cast<uint32_t*>(arr)[2];

    if (mask & 1u) push_estate_tag(arr, kTagExtended);
    if (mask & 2u) push_estate_tag(arr, kTagProperty);
    if (mask & 4u) { push_estate_tag(arr, kTagInterior); push_estate_tag(arr, kTagGarageIn); }

    *static_cast<uintptr_t*>(ret_ptr) = arr;
    if (cnt_cur_est_log.fetch_add(1) < 12) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[GARAJ28] CUR_ESTATES enjekte (mask=%u, len %u -> %u)",
            mask, orig_len, reinterpret_cast<uint32_t*>(arr)[2]);
        log_info(buf);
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
    if (loc_hash != kNewReaHash || !ret_ptr || !g_ocean_owned.load(std::memory_order_relaxed)) return;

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
        std::snprintf(buf, sizeof(buf), "[GARAJ28] OWNER_CHARS(0xB1D2DF12) -> fallback(0x%08X) len=%u",
            fallback_est, (arr2 > 0x10000ULL) ? reinterpret_cast<uint32_t*>(arr2)[2] : 0u);
        log_info(buf);
    }
}

void detour_area_from_hash_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const uint32_t h = static_cast<uint32_t>(ctx->args[0]);
        if (h >= kSlotVolBase && h < kSlotVolBase + static_cast<uint32_t>(kSlotCount)) {
            const int idx = static_cast<int>(h - kSlotVolBase);
            const int32_t synth = kSlotHandleBase + idx;
            *static_cast<int64_t*>(ctx->ret) = static_cast<int64_t>(synth);
            if (cnt_area_log.fetch_add(1) < 20) {
                char buf[160];
                std::snprintf(buf, sizeof(buf), "[GARAJ28] SCRIPT_AREA Slot#%d (0x%08X -> handle=0x%08X)", idx + 1, h, synth);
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
        if (h >= kSlotHandleBase && h < kSlotHandleBase + kSlotCount) {
            const auto& p = kSlotCoords[static_cast<size_t>(h - kSlotHandleBase)];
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
        if (h >= kSlotHandleBase && h < kSlotHandleBase + kSlotCount) {
            const float* pt = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ctx->args) + 8);
            const bool inside = (pt[0] >= kIntMinX && pt[0] <= kIntMaxX) &&
                                (pt[1] >= kIntMinY && pt[1] <= kIntMaxY) &&
                                (pt[2] >= kIntMinZ && pt[2] <= kIntMaxZ);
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
                g_active_ev_count = 0;
            }
        }
    }

    orig_dequeue_events(ctx);

    if (!ctx || !ctx->args || !ctx->ret) return;
    if (group != kEventEstateGroup) return;

    const uint64_t more = *static_cast<uint64_t*>(ctx->ret);
    if (more != 0ULL) return;
    if (!count_ptr || !span_ptr || span_len < 1 || span_len > 64) return;
    if (g_player_char_hash.load(std::memory_order_relaxed) == 0u) return;

    const int32_t cur_count = *count_ptr;
    int32_t batch_count = cur_count - prev_count;
    if (batch_count < 0 || batch_count >= span_len) return;

    std::lock_guard<std::mutex> lk(g_ev_mtx);
    if (g_ev_count == 0) return;

    int32_t next_idx = cur_count;
    while (g_ev_count > 0 && batch_count < span_len && g_active_ev_count < kMaxActiveBatch) {
        const PendingZoneEv ev = g_ev_queue[g_ev_head];
        g_ev_head = (g_ev_head + 1) % g_ev_queue.size();
        --g_ev_count;

        span_ptr[batch_count] = kEventEstateZone;
        g_active_batch[g_active_ev_count++] = ActiveZoneEv{ next_idx, ev.tag, ev.entered, false };
        ++batch_count;
        ++next_idx;
    }
    *count_ptr = next_idx;
}

void detour_get_event_data_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->args && ctx->ret) {
        const int32_t group = static_cast<int32_t>(ctx->args[0]);
        const int32_t idx   = static_cast<int32_t>(ctx->args[1]);
        void* buf_ptr       = reinterpret_cast<void*>(ctx->args[2]);
        const int32_t sz    = static_cast<int32_t>(ctx->args[3]);

        if (group == kEventEstateGroup && sz == 20 && buf_ptr) {
            bool matched = false;
            bool should_log = false;
            uint32_t tag = 0, entered = 0;
            {
                std::lock_guard<std::mutex> lk(g_ev_mtx);
                for (size_t i = 0; i < g_active_ev_count; ++i) {
                    if (g_active_batch[i].idx == idx) {
                        tag     = g_active_batch[i].tag;
                        entered = g_active_batch[i].entered;
                        if (!g_active_batch[i].logged) {
                            g_active_batch[i].logged = true;
                            should_log = true;
                        }
                        matched = true;
                        break;
                    }
                }
            }
            if (matched) {
                const uint32_t ch = g_player_char_hash.load(std::memory_order_relaxed);
                const uint32_t ev[5] = { ch, kNewReaHash, tag, 0u, entered };
                std::memcpy(buf_ptr, ev, sizeof(ev));
                *static_cast<int64_t*>(ctx->ret) = 0;
                if (should_log && cnt_ev_log.fetch_add(1) < 80) {
                    char msg[192];
                    std::snprintf(msg, sizeof(msg),
                        "[GARAJ28] SYNTH_EVENT 1810711807 -> group=%d idx=%d tag=0x%08X enter=%u ch=0x%08X",
                        group, idx, tag, entered, ch);
                    log_info(msg);
                }
                return;
            }
        }
    }
    orig_get_event_data(ctx);
}

// ============================================================================
// v0.9.2: Native Pause Map Bilgi Karti & Lejand Kancalari
// ============================================================================

void detour_find_blip_loc_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int32_t blip_id = static_cast<int32_t>(ctx->args[0]);
        const int32_t ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
        if (blip_id > 0 && blip_id == ocean_id) {
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(kNewReaHash);
            if (cnt_find_blip_log.fetch_add(1) < 6) {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "[GARAJ28] FIND_BLIP_LOCATION(%d) -> 0x%08X", blip_id, kNewReaHash);
                log_info(buf);
            }
            return;
        }
    }
    orig_find_blip_loc(ctx);
}

void detour_find_blip_loc_idx_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        const int32_t blip_id = static_cast<int32_t>(ctx->args[0]);
        const int32_t ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
        if (blip_id > 0 && blip_id == ocean_id) {
            // lo32 = loc_hash, hi32 = slot_index (0)
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(kNewReaHash);
            return;
        }
    }
    orig_find_blip_loc_idx(ctx);
}

void detour_get_blip_name_slot_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        if (static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
            *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(kNewReaHash);
            return;
        }
    }
    orig_get_blip_name_slot(ctx);
}

void detour_get_or_create_blip_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret) {
        if (static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
            const int32_t ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
            if (ocean_id > 0) {
                *static_cast<int64_t*>(ctx->ret) = static_cast<int64_t>(ocean_id);
                return;
            }
        }
    }
    orig_get_or_create_blip(ctx);
}

void detour_try_get_loc_disp_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 3 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint64_t saved0 = ctx->args[0];
        uint8_t* out_ptr = reinterpret_cast<uint8_t*>(ctx->args[2]);
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig_try_get_loc_disp(ctx);
        ctx->args[0] = saved0;

        if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out_ptr) {
            // 24-byte struct: +0x08 = title hash (f_8.f_0), +0x0C = description hash (f_8.f_4)
            const uint32_t desc_hash = *reinterpret_cast<const uint32_t*>(out_ptr + 0x0C);
            *reinterpret_cast<uint32_t*>(out_ptr + 0x08) = kNewReaHash;
            if (cnt_disp_log.fetch_add(1) < 6) {
                char buf[160];
                std::snprintf(buf, sizeof(buf),
                    "[GARAJ28] LOC_DISPLAY_INFO(0xB1D2DF12, st=%u) -> title=0x%08X desc=0x%08X",
                    static_cast<unsigned>(ctx->args[1] & 0xFFu), kNewReaHash, desc_hash);
                log_info(buf);
            }
        }
        return;
    }
    orig_try_get_loc_disp(ctx);
}

void detour_try_get_zone_disp_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 3 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint64_t saved0 = ctx->args[0];
        uint8_t* out_ptr = reinterpret_cast<uint8_t*>(ctx->args[2]);
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig_try_get_zone_disp(ctx);
        ctx->args[0] = saved0;

        if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out_ptr) {
            // 32-byte struct: +0x10 = title hash (f_10.f_0), +0x14 = description hash (f_10.f_4)
            *reinterpret_cast<uint32_t*>(out_ptr + 0x10) = kNewReaHash;
        }
        return;
    }
    orig_try_get_zone_disp(ctx);
}

void detour_remap_rea_arg0(ScrNativeCtx* ctx, ScrNativeWrapFn* orig) {
    if (ctx && ctx->arg_count >= 1 && ctx->args &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint64_t saved0 = ctx->args[0];
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig(ctx);
        ctx->args[0] = saved0;
        return;
    }
    orig(ctx);
}

void detour_try_get_loc_cat_wrap(ScrNativeCtx* ctx)  { detour_remap_rea_arg0(ctx, orig_try_get_loc_cat); }
void detour_try_get_zone_cat_wrap(ScrNativeCtx* ctx) { detour_remap_rea_arg0(ctx, orig_try_get_zone_cat); }
void detour_get_special_type_wrap(ScrNativeCtx* ctx) { detour_remap_rea_arg0(ctx, orig_get_special_type); }
void detour_is_of_loc_type_wrap(ScrNativeCtx* ctx)   { detour_remap_rea_arg0(ctx, orig_is_of_loc_type); }

void detour_get_hash_loc_type_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint64_t saved0 = ctx->args[0];
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig_get_hash_loc_type(ctx);
        ctx->args[0] = saved0;
        if (cnt_legend_log.fetch_add(1) < 4) {
            const uint32_t res = ctx->ret ? *static_cast<const uint32_t*>(ctx->ret) : 0u;
            char buf[128];
            std::snprintf(buf, sizeof(buf), "[GARAJ28] GET_HASH_LOC_TYPE(0xB1D2DF12) -> 0x%08X", res);
            log_info(buf);
        }
        return;
    }
    orig_get_hash_loc_type(ctx);
}

void detour_set_state_flag_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
        g_ocean_state_flags.fetch_or(1u << bit, std::memory_order_relaxed);
        return;
    }
    orig_set_state_flag(ctx);
}

void detour_clear_state_flag_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
        g_ocean_state_flags.fetch_and(~(1u << bit), std::memory_order_relaxed);
        return;
    }
    orig_clear_state_flag(ctx);
}

void detour_get_state_flags_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 1 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        *static_cast<uint64_t*>(ctx->ret) = static_cast<uint64_t>(compute_ocean_state_flags());
        return;
    }
    orig_get_state_flags(ctx);
}

void detour_is_state_flag_set_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint32_t bit = static_cast<uint32_t>(ctx->args[1]) & 31u;
        const uint32_t flags = compute_ocean_state_flags();
        *static_cast<uint64_t*>(ctx->ret) = ((flags & (1u << bit)) != 0u) ? 1ULL : 0ULL;
        return;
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
    if (est_hash == kNewReaHash && ret_ptr) {
        const uint16_t raw = *static_cast<const uint16_t*>(ret_ptr);
        const int32_t free_sp = static_cast<int32_t>(raw & 0xFFu);
        const int32_t prev = g_ocean_free_spots.exchange(free_sp, std::memory_order_relaxed);
        if (prev != free_sp && cnt_lot_log.fetch_add(1) < 30) {
            char buf[128];
            if (free_sp == 0xFF) {
                std::snprintf(buf, sizeof(buf), "[GARAJ28] LOT_INDEX(0xB1D2DF12) -> raw=0x%04X bos_slot=0 (DOLU)", raw);
            } else {
                std::snprintf(buf, sizeof(buf), "[GARAJ28] LOT_INDEX(0xB1D2DF12) -> raw=0x%04X bos_slot=%d", raw, free_sp);
            }
            log_info(buf);
        }
    }
}

// ============================================================================
// v0.9.3: Harita Lejandi (ARACLAR -> GARAJLAR) Enjeksiyonu
// ============================================================================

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
    if (span->count == 0u || span->count >= (kLegendMaxEntries - 1u)) return;

    const bool isOwned = g_ocean_owned.load(std::memory_order_relaxed);
    // Vanilla discovery.zmt: satilik garajlar yalnizca 0xD5DA9DC6'da; sahiplenilenler 0xC2AEC813 + 0xD5DA9DC6'da
    if (cat_hash == kCatGaragesMain && !isOwned) return;

    int donor_idx = -1;
    bool hasStoreNBolt = false;
    for (uint32_t i = 0; i < span->count; ++i) {
        const uint32_t h = *reinterpret_cast<const uint32_t*>(span->ptr + static_cast<size_t>(i) * 32u);
        if (h == kStoreNBoltHash) hasStoreNBolt = true;
        if (h == kNewReaHash) return; // zaten listede
        if (h == kDonorReaHash) donor_idx = static_cast<int>(i);
    }

    // Atlantic henuz kesfedilmediyse bile ana "Garages" kategorisinde ilk garaji klonla
    if (donor_idx < 0 && (cat_hash == kCatGaragesMain || cat_hash == kCatGaragesAlt)) {
        donor_idx = 0;
    }
    if (donor_idx < 0) return;

    record_garage_legend_cat(cat_hash);

    const uint32_t ringIdx = g_legend_ring.fetch_add(1, std::memory_order_relaxed) & (kLegendRingSize - 1u);
    uint8_t* dstBuf = g_legend_bufs[ringIdx];
    const size_t origBytes = static_cast<size_t>(span->count) * 32u;
    std::memcpy(dstBuf, span->ptr, origBytes);

    uint8_t* newElem = dstBuf + origBytes;
    const uint8_t* donorElem = span->ptr + static_cast<size_t>(donor_idx) * 32u;
    std::memcpy(newElem, donorElem, 32u);
    *reinterpret_cast<uint32_t*>(newElem + 0x00) = kNewReaHash;

    // +0x10..+0x1F alani koordinat vektoru ise Ocean Beach merkezini yaz
    const float* df = reinterpret_cast<const float*>(donorElem + 0x10);
    if (std::isfinite(df[0]) && std::isfinite(df[1]) && std::isfinite(df[2]) &&
        (std::fabs(df[0]) > 1.0f || std::fabs(df[1]) > 1.0f)) {
        float* nf = reinterpret_cast<float*>(newElem + 0x10);
        nf[0] = kGarageX;
        nf[1] = kGarageY;
        nf[2] = kGarageZ;
        nf[3] = 0.0f;
    }

    span->ptr   = dstBuf;
    span->count = span->count + 1u;

    const uint32_t stateBit = isOwned ? 2u : 1u;
    const uint32_t prevMask = g_entries_state_logged.fetch_or(stateBit, std::memory_order_relaxed);
    if ((prevMask & stateBit) == 0u || cnt_entries_log.fetch_add(1) < 6) {
        const uint32_t* dw = reinterpret_cast<const uint32_t*>(donorElem);
        const unsigned snbDisc = (has_is_disc && orig_is_discovered) ? orig_is_discovered(kStoreNBoltHash) : 9u;
        const unsigned snbUnl  = (has_unlocked && orig_unlocked)     ? orig_unlocked(kStoreNBoltItem, 0u) : 9u;
        char buf[256];
        std::snprintf(buf, sizeof(buf),
            "[GARAJ28] LEGEND_ENTRIES(cat=0x%08X, owned=%d) +%u -> %u | StoreNBolt=%d (disc=%u unl=%u) | donor[%d]=%08X",
            cat_hash, isOwned ? 1 : 0, span->count - 1u, span->count,
            hasStoreNBolt ? 1 : 0, snbDisc, snbUnl, donor_idx, dw[0]);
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
        if (cat_hash == kCatGaragesMain && !g_ocean_owned.load(std::memory_order_relaxed)) return;
        *out_cnt = *out_cnt + 1;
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
    const uint32_t len = w[2], cap = w[3], elem_sz = w[4];
    if (elem_sz != 4u || cap > 4096u || len == 0u) return;

    uint32_t* elems = reinterpret_cast<uint32_t*>(arr + 0x28);
    bool hasDonor = false;
    for (uint32_t i = 0; i < len; ++i) {
        if (elems[i] == kNewReaHash) return;
        if (elems[i] == kDonorReaHash) hasDonor = true;
    }
    if (!hasDonor) return;

    if (len < cap) {
        elems[len] = kNewReaHash;
        w[2] = len + 1u;
    }
    if (cnt_grp_log.fetch_add(1) < 6) {
        char buf[160];
        std::snprintf(buf, sizeof(buf),
            "[GARAJ28] GROUP_MEMBERS(grp=0x%08X) donor bulundu len=%u cap=%u -> %u",
            grp_hash, len, cap, w[2]);
        log_info(buf);
    }
}

void detour_try_get_loc_coords_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        const uint64_t saved0 = ctx->args[0];
        uint32_t* out4 = reinterpret_cast<uint32_t*>(ctx->args[1]);
        ctx->args[0] = static_cast<uint64_t>(kDonorReaHash);
        orig_try_get_loc_coords(ctx);
        ctx->args[0] = saved0;
        if (*static_cast<uint64_t*>(ctx->ret) != 0ULL && out4) {
            out4[0] = kNewReaHash;
        }
        return;
    }
    orig_try_get_loc_coords(ctx);
}

void detour_try_get_loc_name_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args && ctx->ret &&
        static_cast<uint32_t>(ctx->args[0]) == kNewReaHash) {
        uint32_t* out_name = reinterpret_cast<uint32_t*>(ctx->args[1]);
        if (out_name) *out_name = kNewReaHash;
        *static_cast<uint64_t*>(ctx->ret) = 1ULL;
        return;
    }
    orig_try_get_loc_name(ctx);
}

// ============================================================================
// v0.9.4: Ocean Beach Blip Stili/Ikonu Koruma + Filtre Teshis
// ============================================================================

void detour_blip_set_style_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const int32_t  blip_id  = static_cast<int32_t>(ctx->args[0]);
        const uint32_t style_h  = static_cast<uint32_t>(ctx->args[1]);
        const int32_t  ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
        if (blip_id > 0 && blip_id == ocean_id) {
            const bool allowed = (style_h == kStyleForSale || style_h == kStyleOwnedBase ||
                                  style_h == kStyleOwnedGarage || style_h == kStyleOwnedAlt);
            if (!allowed) {
                if (cnt_blip_guard_log.fetch_add(1) < 10) {
                    char buf[160];
                    std::snprintf(buf, sizeof(buf),
                        "[GARAJ28] KORUMA: BLIP_SET_STYLE(%d, 0x%08X) engellendi", blip_id, style_h);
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
        const int32_t  ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
        if (blip_id > 0 && blip_id == ocean_id && sprite_h != kSpriteGarage) {
            if (cnt_blip_guard_log.fetch_add(1) < 10) {
                char buf[160];
                std::snprintf(buf, sizeof(buf),
                    "[GARAJ28] KORUMA: SET_BLIP_SPRITE(%d, 0x%08X) engellendi", blip_id, sprite_h);
                log_info(buf);
            }
            return;
        }
    }
    orig_set_blip_sprite(ctx);
}

void detour_attach_blip_loc_wrap(ScrNativeCtx* ctx) {
    if (ctx && ctx->arg_count >= 2 && ctx->args) {
        const uint32_t target_h = static_cast<uint32_t>(ctx->args[0]);
        const int32_t  blip_id  = static_cast<int32_t>(ctx->args[1]);
        const int32_t  ocean_id = g_ocean_blip_id.load(std::memory_order_relaxed);
        if ((target_h == kNewReaHash || target_h == kCatGaragesMain || target_h == kCatGaragesAlt ||
             (ocean_id > 0 && blip_id == ocean_id)) && cnt_attach_log.fetch_add(1) < 10) {
            char buf[160];
            std::snprintf(buf, sizeof(buf),
                "[GARAJ28] ATTACH_BLIP_TO_LOC(0x%08X, blip=%d) [ocean=%d]", target_h, blip_id, ocean_id);
            log_info(buf);
        }
    }
    orig_attach_blip_loc(ctx);
}

void detour_inner_pausemap(const float* coords, float radius, uint8_t p2) {
    g_last_pausemap_ms.store(now_ms(), std::memory_order_relaxed);
    orig_inner_pausemap(coords, radius, p2);
}

void detour_goal_ctx_wrap(ScrNativeCtx* ctx) {
    uint32_t goal_hash = (ctx && ctx->arg_count > 0 && ctx->args) ? static_cast<uint32_t>(ctx->args[0]) : 0u;
    orig_goal_ctx_wrap(ctx);
    if (goal_hash == kPausemapGoalCtx && has_inner_pm && orig_inner_pausemap) {
        const int64_t now = now_ms();
        const int64_t pmAge  = (g_last_pausemap_ms.load() > 0) ? (now - g_last_pausemap_ms.load()) : 999999;
        const int64_t g28Age = (g_last_g28_ms.load() > 0) ? (now - g_last_g28_ms.load()) : 999999;
        if (pmAge > 800 && g28Age < 60000) {
            alignas(16) const float focus[4] = { kGarageX, kGarageY, kGarageZ, 0.0f };
            orig_inner_pausemap(focus, 250.0f, 1u);
            if (cnt_goal_log.fetch_add(1) < 10) log_info("[GARAJ28] HARITADA_GOR odaklandi -> Ocean Beach Garage");
        }
    }
}

int32_t detour_validate_list(int32_t inv_id, uintptr_t item_list) { return orig_validate_list(inv_id, item_list); }
int32_t detour_commit_items(int32_t inv_id, const uint64_t* handle_ptr) { return orig_commit_items(inv_id, handle_ptr); }

void cleanup_hooks(const vise_host_api_v1* host) noexcept {
    if (!host || !host->unregister_hook) return;
    auto unreg = [&](bool& flg, vise_handle_t& h) { if (flg) { host->unregister_hook(host->ctx, h); flg = false; } };
    unreg(has_attach_blip_loc,     h_attach_blip_loc);
    unreg(has_set_blip_sprite,     h_set_blip_sprite);
    unreg(has_blip_set_style,      h_blip_set_style);
    unreg(has_try_get_loc_name,    h_try_get_loc_name);
    unreg(has_try_get_loc_coords,  h_try_get_loc_coords);
    unreg(has_get_group_members,   h_get_group_members);
    unreg(has_try_get_loc_cnt,     h_try_get_loc_cnt);
    unreg(has_try_get_loc_entries, h_try_get_loc_entries);
    unreg(has_get_lot_index,       h_get_lot_index);
    unreg(has_is_state_flag_set,  h_is_state_flag_set);
    unreg(has_clear_state_flag,   h_clear_state_flag);
    unreg(has_set_state_flag,     h_set_state_flag);
    unreg(has_get_state_flags,    h_get_state_flags);
    unreg(has_get_hash_loc_type,  h_get_hash_loc_type);
    unreg(has_is_of_loc_type,     h_is_of_loc_type);
    unreg(has_get_special_type,   h_get_special_type);
    unreg(has_try_get_zone_cat,   h_try_get_zone_cat);
    unreg(has_try_get_loc_cat,    h_try_get_loc_cat);
    unreg(has_try_get_zone_disp,  h_try_get_zone_disp);
    unreg(has_try_get_loc_disp,   h_try_get_loc_disp);
    unreg(has_get_or_create_blip, h_get_or_create_blip);
    unreg(has_get_blip_name_slot, h_get_blip_name_slot);
    unreg(has_find_blip_loc_idx,  h_find_blip_loc_idx);
    unreg(has_find_blip_loc,      h_find_blip_loc);
    unreg(has_get_event_data,     h_get_event_data);
    unreg(has_dequeue_events,     h_dequeue_events);
    unreg(has_point_in_area,      h_point_in_area);
    unreg(has_area_pos,           h_area_pos);
    unreg(has_area_from_hash,     h_area_from_hash);
    unreg(has_owner_chars,        h_owner_chars);
    unreg(has_cur_estates_char,   h_cur_estates_char);
    unreg(has_cur_estates,        h_cur_estates);
    unreg(has_estate_cb,          h_estate_cb);
    unreg(has_commit,             h_commit);
    unreg(has_validate,           h_validate);
    unreg(has_owned_items,        h_owned_items);
    unreg(has_blip_text,          h_blip_text);
    unreg(has_assigned_slot,      h_assigned_slot);
    unreg(has_inner_pm,           h_inner_pm);
    unreg(has_goal_ctx,           h_goal_ctx);
    unreg(has_anchor,             h_anchor);
    unreg(has_set_disc,           h_set_disc);
    unreg(has_is_disc,            h_is_disc);
    unreg(has_inv_unl,            h_inv_unl);
    unreg(has_visible,            h_visible);
    unreg(has_unlocked,           h_unlocked);
    unreg(has_flag_set,           h_flag_set);
}

template <typename Fn>
bool try_hook(const vise::Host& api, const char* label, uint64_t rva, Fn* detour,
              Fn** orig, vise_handle_t* handle, const std::array<uint8_t, 16>& exp) {
    if (const auto s = api.register_hook(rva, detour, orig, handle, std::span<const uint8_t>(exp)); s != VISE_OK) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[GARAJ28] UYARI: hook %s basarisiz (err=%d)", label, static_cast<int>(s));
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
    if (const auto status = vise::fill_info(info, "Garaj28Unlock", "1.0.2", "GarajMod"); status != VISE_OK) return status;

    has_flag_set = try_hook(api, "FLAG_SET",    kRvaUnlockFlagSet, detour_flag_set, &orig_flag_set, &h_flag_set, kExpFlagSet);
    has_unlocked = try_hook(api, "IS_UNLOCKED", kRvaIsUnlocked,    detour_unlocked, &orig_unlocked, &h_unlocked, kExpUnlocked);
    has_visible  = try_hook(api, "IS_VISIBLE",  kRvaIsVisible,     detour_visible,  &orig_visible,  &h_visible,  kExpVisible);
    if (!has_flag_set || !has_unlocked || !has_visible) { cleanup_hooks(host); return VISE_ERR_NOT_SUPPORTED; }

    has_inv_unl          = try_hook(api, "INV_UNLOCK_CHECK",   kRvaInvUnlockCheck,      detour_inv_unlock_check,       &orig_inv_unlock_check, &h_inv_unl,          kExpInvUnlockCheck);
    has_is_disc          = try_hook(api, "IS_DISCOVERED",      kRvaIsDiscovered,        detour_is_discovered,          &orig_is_discovered,    &h_is_disc,          kExpIsDiscovered);
    has_set_disc         = try_hook(api, "SET_DISCOVERED",     kRvaSetDiscovered,       detour_set_discovered,         &orig_set_discovered,   &h_set_disc,         kExpSetDiscovered);
    has_anchor           = try_hook(api, "ANCHOR_COORDS_WRAP", kRvaWrapAnchorCoords,    detour_anchor_wrap,            &orig_anchor_wrap,      &h_anchor,           kExpWrapAnchorCoords);
    has_goal_ctx         = try_hook(api, "ACTIVATE_GOAL_CTX",  kRvaWrapActivateGoalCtx, detour_goal_ctx_wrap,          &orig_goal_ctx_wrap,    &h_goal_ctx,         kExpWrapActivateGoalCtx);
    has_inner_pm         = try_hook(api, "INNER_SET_PAUSEMAP", kRvaInnerSetPausemap,    detour_inner_pausemap,         &orig_inner_pausemap,   &h_inner_pm,         kExpInnerSetPausemap);
    has_assigned_slot    = try_hook(api, "ASSIGNED_SLOT_ID",   kRvaWrapAssignedSlot,    detour_assigned_slot_wrap,     &orig_assigned_slot,    &h_assigned_slot,    kExpWrapAssignedSlot);
    has_blip_text        = try_hook(api, "BLIP_SET_TEXT",      kRvaWrapBlipSetText,     detour_blip_set_text_wrap,     &orig_blip_set_text,    &h_blip_text,        kExpWrapBlipSetText);
    has_owned_items      = try_hook(api, "OWNED_ITEMS",        kRvaWrapOwnedItems,      detour_owned_items_wrap,       &orig_owned_items,      &h_owned_items,      kExpWrapOwnedItems);
    has_validate         = try_hook(api, "VALIDATE_ITEM_LIST", kRvaValidateItemList,    detour_validate_list,          &orig_validate_list,    &h_validate,         kExpValidateItemList);
    has_commit           = try_hook(api, "COMMIT_ITEMS",       kRvaCommitItems,         detour_commit_items,           &orig_commit_items,     &h_commit,           kExpCommitItems);
    has_estate_cb        = try_hook(api, "ESTATE_CB",          kRvaEstateCb,            detour_estate_cb,              &orig_estate_cb,        &h_estate_cb,        kExpEstateCb);
    has_cur_estates      = try_hook(api, "CUR_OWNED_ESTATES",  kRvaWrapCurOwnedEstates, detour_cur_owned_estates_wrap, &orig_cur_estates,      &h_cur_estates,      kExpWrapCurOwnedEstates);
    has_cur_estates_char = try_hook(api, "CUR_OWNED_FOR_CHAR", kRvaWrapCurOwnedForChar, detour_cur_owned_for_char_wrap,&orig_cur_estates_char, &h_cur_estates_char, kExpWrapCurOwnedForChar);
    has_owner_chars      = try_hook(api, "OWNER_CHARS",        kRvaWrapOwnerChars,      detour_owner_chars_wrap,       &orig_owner_chars,      &h_owner_chars,      kExpWrapOwnerChars);
    has_area_from_hash   = try_hook(api, "AREA_FROM_HASH",     kRvaWrapAreaFromHash,    detour_area_from_hash_wrap,    &orig_area_from_hash,   &h_area_from_hash,   kExpWrapAreaFromHash);
    has_area_pos         = try_hook(api, "AREA_POS",           kRvaWrapAreaPos,         detour_area_pos_wrap,          &orig_area_pos,         &h_area_pos,         kExpWrapAreaPos);
    has_point_in_area    = try_hook(api, "POINT_IN_AREA",      kRvaWrapPointInArea,     detour_point_in_area_wrap,     &orig_point_in_area,    &h_point_in_area,    kExpWrapPointInArea);
    has_dequeue_events   = try_hook(api, "DEQUEUE_EVENTS",     kRvaWrapDequeueEvents,   detour_dequeue_events_wrap,    &orig_dequeue_events,   &h_dequeue_events,   kExpWrapDequeueEvents);
    has_get_event_data   = try_hook(api, "GET_EVENT_DATA",     kRvaWrapGetEventData,    detour_get_event_data_wrap,    &orig_get_event_data,   &h_get_event_data,   kExpWrapGetEventData);

    // v0.9.2 Pause Map Bilgi Karti + Lejand kancalari
    has_find_blip_loc      = try_hook(api, "FIND_BLIP_LOC",       kRvaWrapFindBlipLoc,       detour_find_blip_loc_wrap,      &orig_find_blip_loc,      &h_find_blip_loc,      kExpWrapFindBlipLoc);
    has_find_blip_loc_idx  = try_hook(api, "FIND_BLIP_LOC_IDX",   kRvaWrapFindBlipLocIdx,    detour_find_blip_loc_idx_wrap,  &orig_find_blip_loc_idx,  &h_find_blip_loc_idx,  kExpWrapFindBlipLocIdx);
    has_get_blip_name_slot = try_hook(api, "GET_BLIP_NAME_SLOT",  kRvaWrapGetBlipNameSlot,   detour_get_blip_name_slot_wrap, &orig_get_blip_name_slot, &h_get_blip_name_slot, kExpWrapGetBlipNameSlot);
    has_get_or_create_blip = try_hook(api, "GET_OR_CREATE_BLIP",  kRvaWrapGetOrCreateBlip,   detour_get_or_create_blip_wrap, &orig_get_or_create_blip, &h_get_or_create_blip, kExpWrapGetOrCreateBlip);
    has_try_get_loc_disp   = try_hook(api, "TRY_GET_LOC_DISP",    kRvaWrapTryGetLocDisp,     detour_try_get_loc_disp_wrap,   &orig_try_get_loc_disp,   &h_try_get_loc_disp,   kExpWrapTryGetLocDisp);
    has_try_get_zone_disp  = try_hook(api, "TRY_GET_ZONE_DISP",   kRvaWrapTryGetZoneDisp,    detour_try_get_zone_disp_wrap,  &orig_try_get_zone_disp,  &h_try_get_zone_disp,  kExpWrapTryGetZoneDisp);
    has_try_get_loc_cat    = try_hook(api, "TRY_GET_LOC_CAT",     kRvaWrapTryGetLocCat,      detour_try_get_loc_cat_wrap,    &orig_try_get_loc_cat,    &h_try_get_loc_cat,    kExpWrapTryGetLocCat);
    has_try_get_zone_cat   = try_hook(api, "TRY_GET_ZONE_CAT",    kRvaWrapTryGetZoneCat,     detour_try_get_zone_cat_wrap,   &orig_try_get_zone_cat,   &h_try_get_zone_cat,   kExpWrapTryGetZoneCat);
    has_get_special_type   = try_hook(api, "GET_SPECIAL_TYPE",    kRvaWrapGetSpecialType,    detour_get_special_type_wrap,   &orig_get_special_type,   &h_get_special_type,   kExpWrapGetSpecialType);
    has_is_of_loc_type     = try_hook(api, "IS_OF_LOC_TYPE",      kRvaWrapIsOfLocType,       detour_is_of_loc_type_wrap,     &orig_is_of_loc_type,     &h_is_of_loc_type,     kExpWrapIsOfLocType);
    has_get_hash_loc_type  = try_hook(api, "GET_HASH_LOC_TYPE",   kRvaWrapGetHashLocType,    detour_get_hash_loc_type_wrap,  &orig_get_hash_loc_type,  &h_get_hash_loc_type,  kExpWrapGetHashLocType);
    has_get_state_flags    = try_hook(api, "GET_STATE_FLAGS",     kRvaWrapGetStateFlags,     detour_get_state_flags_wrap,    &orig_get_state_flags,    &h_get_state_flags,    kExpWrapGetStateFlags);
    has_set_state_flag     = try_hook(api, "SET_STATE_FLAG",      kRvaWrapSetStateFlag,      detour_set_state_flag_wrap,     &orig_set_state_flag,     &h_set_state_flag,     kExpWrapSetStateFlag);
    has_clear_state_flag   = try_hook(api, "CLEAR_STATE_FLAG",    kRvaWrapClearStateFlag,    detour_clear_state_flag_wrap,   &orig_clear_state_flag,   &h_clear_state_flag,   kExpWrapClearStateFlag);
    has_is_state_flag_set   = try_hook(api, "IS_STATE_FLAG_SET",   kRvaWrapIsStateFlagSet,    detour_is_state_flag_set_wrap,  &orig_is_state_flag_set,  &h_is_state_flag_set,  kExpWrapIsStateFlagSet);
    has_get_lot_index       = try_hook(api, "GET_LOT_INDEX",       kRvaWrapGetLotIndexEstate, detour_get_lot_index_wrap,      &orig_get_lot_index,      &h_get_lot_index,      kExpWrapGetLotIndexEstate);

    // v0.9.3 Harita Lejandi (ARACLAR -> GARAJLAR) kancalari
    has_try_get_loc_entries = try_hook(api, "TRY_GET_LOC_ENTRIES", kRvaWrapTryGetLocEntries,  detour_try_get_loc_entries_wrap,&orig_try_get_loc_entries,&h_try_get_loc_entries,kExpWrapTryGetLocEntries);
    has_try_get_loc_cnt     = try_hook(api, "TRY_GET_LOC_CNT",     kRvaWrapTryGetLocEntryCnt, detour_try_get_loc_cnt_wrap,    &orig_try_get_loc_cnt,    &h_try_get_loc_cnt,    kExpWrapTryGetLocEntryCnt);
    has_get_group_members   = try_hook(api, "GET_GROUP_MEMBERS",   kRvaWrapGetGroupMembers,   detour_get_group_members_wrap,  &orig_get_group_members,  &h_get_group_members,  kExpWrapGetGroupMembers);
    has_try_get_loc_coords  = try_hook(api, "TRY_GET_LOC_COORDS",  kRvaWrapTryGetLocCoords,   detour_try_get_loc_coords_wrap, &orig_try_get_loc_coords, &h_try_get_loc_coords, kExpWrapTryGetLocCoords);
    has_try_get_loc_name    = try_hook(api, "TRY_GET_LOC_NAME",    kRvaWrapTryGetLocName,     detour_try_get_loc_name_wrap,   &orig_try_get_loc_name,   &h_try_get_loc_name,   kExpWrapTryGetLocName);

    // v0.9.4 Blip koruma + filtre teshis kancalari
    has_blip_set_style      = try_hook(api, "BLIP_SET_STYLE",      kRvaWrapBlipSetStyle,      detour_blip_set_style_wrap,     &orig_blip_set_style,     &h_blip_set_style,     kExpWrapBlipSetStyle);
    has_set_blip_sprite     = try_hook(api, "SET_BLIP_SPRITE",     kRvaWrapSetBlipSprite,     detour_set_blip_sprite_wrap,    &orig_set_blip_sprite,    &h_set_blip_sprite,    kExpWrapSetBlipSprite);
    has_attach_blip_loc     = try_hook(api, "ATTACH_BLIP_TO_LOC",  kRvaWrapAttachBlipLoc,     detour_attach_blip_loc_wrap,    &orig_attach_blip_loc,    &h_attach_blip_loc,    kExpWrapAttachBlipLoc);

    session = api;
    char msg[256];
    std::snprintf(msg, sizeof(msg),
        "[GARAJ28] v1.0.2 aktif (5-slot) | area=%d/%d/%d ev=%d/%d | card=%d/%d/%d/%d lot=%d | legend=%d/%d/%d/%d/%d | guard=%d/%d/%d sdisc=%d",
        has_area_from_hash?1:0, has_area_pos?1:0, has_point_in_area?1:0,
        has_dequeue_events?1:0, has_get_event_data?1:0,
        has_find_blip_loc?1:0, has_try_get_loc_disp?1:0, has_get_state_flags?1:0, has_get_hash_loc_type?1:0,
        has_get_lot_index?1:0,
        has_try_get_loc_entries?1:0, has_try_get_loc_cnt?1:0, has_get_group_members?1:0,
        has_try_get_loc_coords?1:0, has_try_get_loc_name?1:0,
        has_blip_set_style?1:0, has_set_blip_sprite?1:0, has_attach_blip_loc?1:0, has_set_disc?1:0);
    session.log(VISE_LOG_INFO, msg);
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (session.get() != host) return;
    cleanup_hooks(host);
    session.log(VISE_LOG_INFO, "[GARAJ28] Garaj28Unlock v1.0.2 kapatildi");
    session = vise::Host(nullptr);
}
