#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj10 { int tag = 1; sfloat smooth; span<float, 3> samples = {1.0f}; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj10>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj10) == 48, "SNEX ABI mismatch: Obj10 size");
static_assert(alignof(Obj10) == 16, "SNEX ABI mismatch: Obj10 alignment");
static_assert(offsetof(Obj10, tag) == 0, "SNEX ABI mismatch: Obj10::tag offset");
static_assert(sizeof(decltype(Obj10::tag)) == 4, "SNEX ABI mismatch: Obj10::tag size");
static_assert(offsetof(Obj10, smooth) == 4, "SNEX ABI mismatch: Obj10::smooth offset");
static_assert(sizeof(decltype(Obj10::smooth)) == 24, "SNEX ABI mismatch: Obj10::smooth size");
static_assert(offsetof(Obj10, samples) == 32, "SNEX ABI mismatch: Obj10::samples offset");
static_assert(sizeof(decltype(Obj10::samples)) == 16, "SNEX ABI mismatch: Obj10::samples size");

#endif
