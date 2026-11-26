#if SNEX_STATIC_CHECKS
// object definition: 

// assertions: 
static_assert(std::is_standard_layout<MonoSample>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(MonoSample) == 48, "SNEX ABI mismatch: MonoSample size");
static_assert(alignof(MonoSample) == 16, "SNEX ABI mismatch: MonoSample alignment");
static_assert(offsetof(MonoSample, rootNote) == 0, "SNEX ABI mismatch: MonoSample::rootNote offset");
static_assert(sizeof(decltype(MonoSample::rootNote)) == 8, "SNEX ABI mismatch: MonoSample::rootNote size");
static_assert(offsetof(MonoSample, noteNumber) == 8, "SNEX ABI mismatch: MonoSample::noteNumber offset");
static_assert(sizeof(decltype(MonoSample::noteNumber)) == 8, "SNEX ABI mismatch: MonoSample::noteNumber size");
static_assert(offsetof(MonoSample, loopRange) == 16, "SNEX ABI mismatch: MonoSample::loopRange offset");
static_assert(sizeof(decltype(MonoSample::loopRange)) == 8, "SNEX ABI mismatch: MonoSample::loopRange size");
static_assert(offsetof(MonoSample, velocity) == 24, "SNEX ABI mismatch: MonoSample::velocity offset");
static_assert(sizeof(decltype(MonoSample::velocity)) == 4, "SNEX ABI mismatch: MonoSample::velocity size");
static_assert(offsetof(MonoSample, roundRobin) == 28, "SNEX ABI mismatch: MonoSample::roundRobin offset");
static_assert(sizeof(decltype(MonoSample::roundRobin)) == 4, "SNEX ABI mismatch: MonoSample::roundRobin size");
static_assert(offsetof(MonoSample, data) == 32, "SNEX ABI mismatch: MonoSample::data offset");
static_assert(sizeof(decltype(MonoSample::data)) == 16, "SNEX ABI mismatch: MonoSample::data size");

#endif
