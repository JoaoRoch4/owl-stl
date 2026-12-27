// SPDX-License-Identifier: BSD-3-Clause
#include "owl/external/qt/agent/agent.h"

namespace owl::external::qt::agent {

class Agent::Impl {};

Agent::Agent(QQuickWindow* /*window*/, AppSide* /*app*/,
             owl::external::qt::log::Ring* /*ring*/, QObject* parent)
    : QObject(parent), impl_(std::make_unique<Impl>()) {}

Agent::~Agent() = default;

bool Agent::start(Options /*options*/) { return false; }

void Agent::stop() {}

bool Agent::running() const { return false; }

QString Agent::where() const { return {}; }

QString Agent::error() const { return {}; }

}  // namespace owl::external::qt::agent
