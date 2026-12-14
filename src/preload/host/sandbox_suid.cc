// Copyright 2019 Endless Mobile, Inc.
// Portions copyright 2015 The Chromium Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <sys/stat.h>

#include "base/base.h"
#include "preload/declare_override.h"
#include "preload/host/sandbox_path.h"

// Pretend that chrome-sandbox exists and is a setuid binary.

using namespace zypak;

DECLARE_OVERRIDE(int, access, const char* path, int mode) {
  auto original = LoadOriginal();

  if (SandboxPath::instance()->LooksLikeSandboxPath(path)) {
    SandboxPath::instance()->set_sandbox_path(path);
    return 0;
  }

  return original(path, mode);
}

DECLARE_OVERRIDE(int, __xstat64, int ver, const char* path, struct stat64* buf) {
  auto original = LoadOriginal();

  if (SandboxPath::instance()->LooksLikeSandboxPath(path)) {
    buf->st_uid = 0;
    buf->st_mode = S_ISUID | S_IXOTH;

    SandboxPath::instance()->set_sandbox_path(path);
    return 0;
  }

  return original(ver, path, buf);
}

// glibc 2.33 and later export stat and stat64 as functions: a Chromium built
// against such a glibc (Qt WebEngine's prebuilt binaries, built on RHEL 9)
// calls them directly instead of __xstat64, and would find no SUID sandbox
// helper ("The SUID sandbox helper binary is missing") inside Flatpak.
static void FakeSuidHelper(struct stat64* buf) {
  *buf = {};
  buf->st_uid = 0;
  buf->st_mode = S_IFREG | S_ISUID | S_IRWXU | S_IXGRP | S_IXOTH;
}

DECLARE_OVERRIDE(int, stat64, const char* path, struct stat64* buf) {
  auto original = LoadOriginal();

  if (path != nullptr && SandboxPath::instance()->LooksLikeSandboxPath(path)) {
    FakeSuidHelper(buf);
    SandboxPath::instance()->set_sandbox_path(path);
    return 0;
  }

  return original(path, buf);
}

static_assert(sizeof(struct stat) == sizeof(struct stat64), "64-bit only");

DECLARE_OVERRIDE(int, stat, const char* path, struct stat* buf) {
  auto original = LoadOriginal();

  if (path != nullptr && SandboxPath::instance()->LooksLikeSandboxPath(path)) {
    FakeSuidHelper(reinterpret_cast<struct stat64*>(buf));
    SandboxPath::instance()->set_sandbox_path(path);
    return 0;
  }

  return original(path, buf);
}
