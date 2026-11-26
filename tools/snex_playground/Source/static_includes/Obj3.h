#if SNEX_STATIC_CHECKS
// object definition: 
struct Obj3 { span<int, 3> x = {90}; span<span<float, 3>, 3> data; }; 
// assertions: 
static_assert(std::is_standard_layout<Obj3>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(Obj3) == 64, "SNEX ABI mismatch: Obj3 size");
static_assert(alignof(Obj3) == 16, "SNEX ABI mismatch: Obj3 alignment");
static_assert(offsetof(Obj3, x) == 0, "SNEX ABI mismatch: Obj3::x offset");
static_assert(sizeof(decltype(Obj3::x)) == 16, "SNEX ABI mismatch: Obj3::x size");
static_assert(offsetof(Obj3, data) == 16, "SNEX ABI mismatch: Obj3::data offset");
static_assert(sizeof(decltype(Obj3::data)) == 48, "SNEX ABI mismatch: Obj3::data size");

#endif
