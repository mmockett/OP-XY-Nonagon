#pragma once
#include <opxy/testing/Doubles.hpp>

namespace {
opxy::draw::SampleOverview overview;

opxy::SampleScreenInput snapshot(const opxy::draw::Input& input) {
    opxy::testing::setSampleOverview(overview);
    return {input, false, {}, {}, {}};
}
}
