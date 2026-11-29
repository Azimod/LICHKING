// Independently decode as the Vanilla server does, not with our matching reader/writer pair.
#include "objects.hpp"
#include <cmath>
#include <cstdio>
using namespace w3n;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static constexpr uint64_t ship = 0x1FC0000000028407ull;

static void serverDecode(const Bytes& bytes, float tx, float ty, float tz) {
    Reader r(bytes);
    CHECK(r.packedGuid() == 0);
    CHECK(r.u32() & MoveFlag::OnTransport);
    r.u16(); r.u32();
    r.f32(); r.f32(); r.f32(); r.f32();
    CHECK(r.packedGuid() == ship);
    CHECK(std::fabs(r.f32() - tx) < 0.001f);
    CHECK(std::fabs(r.f32() - ty) < 0.001f);
    CHECK(std::fabs(r.f32() - tz) < 0.001f);
    r.f32(); r.u32(); r.u8(); r.u32();
    CHECK(!r.bad && r.left() == 0);
}
int main() {
    Mover m;
    m.reset(1318, -4658, 54, 1, 1000);
    m.setTransport(ship, -5, 0.5f, -17.9f, 0.25f, 1100);
    CHECK(m.queue().size() == 1 && m.queue().back().opcode == MoveOp::Heartbeat);
    serverDecode(m.queue().back().data, -5, 0.5f, -17.9f);
    m.queue().clear();
    // Standing on deck must keep sending passenger state, even with no movement keys held.
    m.update(0, 1318, -4658, 54, 1, 1600);
    CHECK(m.queue().size() == 1);
    if (!m.queue().empty()) serverDecode(m.queue().back().data, -5, 0.5f, -17.9f);
    m.queue().clear();
    m.setTransportOffset(2, -7, -17.9f, 0.25f);
    m.update(MoveFlag::Forward, 1320, -4640, 54, 1, 1700);
    CHECK(!m.queue().empty());
    if (!m.queue().empty()) serverDecode(m.queue().back().data, 2, -7, -17.9f);

    // Relayed movement carries a packed MOVER prefix and a packed transport GUID.
    Writer relay;
    relay.packedGuid(77);
    MovementInfo relayed;
    relayed.flags = MoveFlag::OnTransport;
    relayed.time = 2000;
    relayed.x = 1318; relayed.y = -4658; relayed.z = 54; relayed.o = 1;
    relayed.transportGuid = ship;
    relayed.tx = -5; relayed.ty = 0.5f; relayed.tz = -17.9f; relayed.to = 0.25f;
    writeMovementInfo(relay, relayed);
    ObjectTable objects;
    Writer create;
    create.u32(1); create.u8(3); create.packedGuid(77); create.u8(4);
    create.u16(0x40); create.f32(0); create.f32(0); create.f32(0); create.f32(0); create.u8(0);
    CHECK(objects.parseUpdate(create.b.data(), create.b.size(), 1000));
    CHECK(objects.handle(MoveOp::Heartbeat, relay.b, 2000));
    const auto* passenger = objects.find(77);
    CHECK(passenger && passenger->mv.transportGuid == ship);
    if (passenger) CHECK(std::fabs(passenger->mv.tz + 17.9f) < 0.001f);
    printf("MOVEMENT-TRANSPORT-WIRE: %s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
