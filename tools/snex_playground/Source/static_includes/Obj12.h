#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj12 { int tag = 1; ExternalData data; span<int, 3> values = {1}; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj12>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj12) == 64, "SNEX ABI mismatch: Obj12 size");
static_assert(alignof(Obj12) == 16, "SNEX ABI mismatch: Obj12 alignment");
static_assert(offsetof(Obj12, tag) == 0, "SNEX ABI mismatch: Obj12::tag offset");
static_assert(sizeof(decltype(Obj12::tag)) == 4, "SNEX ABI mismatch: Obj12::tag size");
static_assert(offsetof(Obj12, data) == 8, "SNEX ABI mismatch: Obj12::data offset");
static_assert(sizeof(decltype(Obj12::data)) == 40, "SNEX ABI mismatch: Obj12::data size");
static_assert(offsetof(Obj12, values) == 48, "SNEX ABI mismatch: Obj12::values offset");
static_assert(sizeof(decltype(Obj12::values)) == 16, "SNEX ABI mismatch: Obj12::values size");

#endif
