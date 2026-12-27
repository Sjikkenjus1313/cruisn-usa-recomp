// SPDX-License-Identifier: GPL-2.0-or-later
#include "stage99z3_guards.hpp"

// Give the verifier declared by the host a separate instance for each thread.
thread_local decltype(z3::live) z3::live;
