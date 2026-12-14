#include "pump_gateway.hpp"

int main() { return pump::gateway_version() == 1 ? 0 : 1; }
