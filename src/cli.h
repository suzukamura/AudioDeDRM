// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

// Runs the headless command line interface.  Returns a process exit code.
int runCli(const QStringList &arguments);
