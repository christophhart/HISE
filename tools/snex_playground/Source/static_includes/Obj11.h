#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj11 { int tag = 1; PrepareSpecs specs; span<double, 3> data = {1.0}; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj11>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj11) == 64, "SNEX ABI mismatch: Obj11 size");
static_assert(alignof(Obj11) == 16, "SNEX ABI mismatch: Obj11 alignment");
static_assert(offsetof(Obj11, tag) == 0, "SNEX ABI mismatch: Obj11::tag offset");
static_assert(sizeof(decltype(Obj11::tag)) == 4, "SNEX ABI mismatch: Obj11::tag size");
static_assert(offsetof(Obj11, specs) == 8, "SNEX ABI mismatch: Obj11::specs offset");
static_assert(sizeof(decltype(Obj11::specs)) == 24, "SNEX ABI mismatch: Obj11::specs size");
static_assert(offsetof(Obj11, data) == 32, "SNEX ABI mismatch: Obj11::data offset");
static_assert(sizeof(decltype(Obj11::data)) == 32, "SNEX ABI mismatch: Obj11::data size");

#endif
