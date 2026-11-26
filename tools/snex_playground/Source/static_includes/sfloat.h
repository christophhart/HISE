#if SNEX_STATIC_CHECKS
// object definition: 

// assertions: 
static_assert(std::is_standard_layout<sfloat>::value, "SNEX ABI requires a standard-layout class");
static_assert(sizeof(sfloat) == 24, "SNEX ABI mismatch: sfloat size");
static_assert(alignof(sfloat) == 4, "SNEX ABI mismatch: sfloat alignment");
static_assert(offsetof(sfloat, value) == 0, "SNEX ABI mismatch: sfloat::value offset");
static_assert(sizeof(decltype(sfloat::value)) == 4, "SNEX ABI mismatch: sfloat::value size");
static_assert(offsetof(sfloat, targetValue) == 4, "SNEX ABI mismatch: sfloat::targetValue offset");
static_assert(sizeof(decltype(sfloat::targetValue)) == 4, "SNEX ABI mismatch: sfloat::targetValue size");
static_assert(offsetof(sfloat, delta) == 8, "SNEX ABI mismatch: sfloat::delta offset");
static_assert(sizeof(decltype(sfloat::delta)) == 4, "SNEX ABI mismatch: sfloat::delta size");
static_assert(offsetof(sfloat, stepDivider) == 12, "SNEX ABI mismatch: sfloat::stepDivider offset");
static_assert(sizeof(decltype(sfloat::stepDivider)) == 4, "SNEX ABI mismatch: sfloat::stepDivider size");
static_assert(offsetof(sfloat, numSteps) == 16, "SNEX ABI mismatch: sfloat::numSteps offset");
static_assert(sizeof(decltype(sfloat::numSteps)) == 4, "SNEX ABI mismatch: sfloat::numSteps size");
static_assert(offsetof(sfloat, stepsToDo) == 20, "SNEX ABI mismatch: sfloat::stepsToDo offset");
static_assert(sizeof(decltype(sfloat::stepsToDo)) == 4, "SNEX ABI mismatch: sfloat::stepsToDo size");

#endif
