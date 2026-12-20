// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#pragma once
// Embedded covers that were read in full but could not be decoded (damaged or an unsupported
// picture type), remembered until the app closes so scrolling back over them does not read the
// audio file (a network share, often) and fail to decode it again and again.
//
// Only a picture that was really read and rejected is recorded, never a failed read: a share that
// is briefly offline must not blank covers for the rest of the session. The entry is named after
// the file, byte range and file time, so a file that changes is tried again. Any thread.
#include <string>

namespace cr {

[[nodiscard]] bool CoverKnownBad(const std::string& signature);
void CoverMarkBad(const std::string& signature);
void CoverForgetAllBad();  // tests; also the way to retry everything

}  // namespace cr
