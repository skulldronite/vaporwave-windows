// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Vishan Karunaratne (skulldronite)
#include "audio/ExportNaming.h"
#include "audio/ExportWriter.h"
#include "library/TagReader.h"
#include "util/I18n.h"
#include "util/Text.h"

#include <fileref.h>
#include <flac/flacfile.h>
#include <flac/flacpicture.h>
#include <mpeg/id3v2/frames/attachedpictureframe.h>
#include <mpeg/id3v2/id3v2tag.h>
#include <mpeg/mpegfile.h>
#include <tpropertymap.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>

namespace vw::export_detail {
namespace {
bool TimedLyrics(const TagLib::StringList& values) {
  return std::ranges::any_of(values, [](const TagLib::String& value) {
    const auto text = value.to8Bit(true);
    for (size_t at = 0; at + 4 < text.size(); ++at) {
      if (text[at] != '[') continue;
      size_t cursor = at + 1;
      while (cursor < text.size() && text[cursor] >= '0' && text[cursor] <= '9')
        ++cursor;
      if (cursor > at + 1 && cursor + 2 < text.size() && text[cursor] == ':' &&
          text[cursor + 1] >= '0' && text[cursor + 1] <= '9' && text[cursor + 2] >= '0' &&
          text[cursor + 2] <= '9')
        return true;
    }
    return false;
  });
}
}  // namespace
void CopyTags(const ExportOptions& options, const std::filesystem::path& temporary) {
  TagLib::FileRef const source(PathFromUtf8(options.source.path).c_str(), false);
  TagLib::FileRef target(temporary.c_str(), false);
  if (target.isNull()) throw std::runtime_error(Tr("Could not open the new copy for metadata."));
  if (!source.isNull()) {
    auto props = source.file()->properties();
    if (options.speed != 1 || options.start != 0 ||
        options.end < options.source.durationSec - .001) {
      for (const auto* key : {"LYRICS", "UNSYNCEDLYRICS"})
        if (props.contains(key) && TimedLyrics(props[key])) props.erase(key);
    }
    // ReplayGain and duration tags describe the original encoding, not this processed copy.
    props.erase("LENGTH");
    TagLib::StringList remove;
    for (auto const& entry : props)
      if (entry.first.startsWith("REPLAYGAIN_") || entry.first.startsWith("R128_"))
        remove.append(entry.first);
    for (auto const& key : remove)
      props.erase(key);
    target.file()->setProperties(props);
  }
  auto props = target.file()->properties();
  // PropertyMap::insert appends values, unlike Map::insert. Replace the source title.
  props.erase("TITLE");
  props.insert("TITLE",
               TagLib::StringList(TagLib::String(ExportTitle(options), TagLib::String::UTF8)));
  target.file()->setProperties(props);
  auto image = ReadCoverBytes(options.source);
  if (!image.empty() && image.size() < static_cast<size_t>(20 * 1024 * 1024)) {
    TagLib::ByteVector const bytes(reinterpret_cast<const char*>(image.data()),
                                   static_cast<unsigned int>(image.size()));
    const char* mime = "";
    if (image.size() >= 8 && image[0] == 0x89 && image[1] == 'P')
      mime = "image/png";
    else if (image.size() >= 2 && image[0] == 0xff && image[1] == 0xd8)
      mime = "image/jpeg";
    if ((*mime) != 0) {
      if (auto* mp3 = dynamic_cast<TagLib::MPEG::File*>(target.file())) {
        auto picture = std::make_unique<TagLib::ID3v2::AttachedPictureFrame>();
        picture->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
        picture->setMimeType(mime);
        picture->setPicture(bytes);
        mp3->ID3v2Tag(true)->addFrame(picture.release());  // the tag owns it now
      } else if (auto* flac = dynamic_cast<TagLib::FLAC::File*>(target.file())) {
        auto picture = std::make_unique<TagLib::FLAC::Picture>();
        picture->setType(TagLib::FLAC::Picture::FrontCover);
        picture->setMimeType(mime);
        picture->setData(bytes);
        flac->addPicture(picture.release());  // the file owns it now
      }
    }
  }
  if (!target.save()) throw std::runtime_error(Tr("Could not save metadata to the new copy."));
}
}  // namespace vw::export_detail
