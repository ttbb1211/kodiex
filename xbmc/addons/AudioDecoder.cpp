/*
 *  Copyright (C) 2013 Arne Morten Kvarving
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "AudioDecoder.h"

#include "addons/interfaces/AudioEngine.h"
#include "cores/AudioEngine/Utils/AEUtil.h"
#include "music/tags/MusicInfoTag.h"
#include "music/tags/TagLoaderTagLib.h"
#include "filesystem/File.h"
#include "utils/CharsetConverter.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/Utf8Utils.h"
#include "utils/XBMCTinyXML.h"
#include "utils/log.h"

#include <cstdlib>
#include <map>
#include <mutex>

namespace ADDON
{
namespace
{
struct SacdXmlTrack
{
  std::string title;
  std::string artist;
  std::string albumArtist;
  std::string album;
  std::string genre;
};

bool DecodeUtf8Char(const std::string& str, size_t& pos, uint32_t& cp)
{
  unsigned char c = static_cast<unsigned char>(str[pos]);
  if (c < 0x80)
  {
    cp = c;
    ++pos;
    return true;
  }
  if ((c & 0xE0) == 0xC0 && pos + 1 < str.size())
  {
    cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(str[pos + 1]) & 0x3F);
    pos += 2;
    return true;
  }
  if ((c & 0xF0) == 0xE0 && pos + 2 < str.size())
  {
    cp = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(str[pos + 1]) & 0x3F) << 6) |
         (static_cast<unsigned char>(str[pos + 2]) & 0x3F);
    pos += 3;
    return true;
  }
  if ((c & 0xF8) == 0xF0 && pos + 3 < str.size())
  {
    cp = ((c & 0x07) << 18) | ((static_cast<unsigned char>(str[pos + 1]) & 0x3F) << 12) |
         ((static_cast<unsigned char>(str[pos + 2]) & 0x3F) << 6) |
         (static_cast<unsigned char>(str[pos + 3]) & 0x3F);
    pos += 4;
    return true;
  }
  ++pos;
  return false;
}

bool HasAsianScript(const std::string& str)
{
  size_t pos = 0;
  while (pos < str.size())
  {
    uint32_t cp = 0;
    if (DecodeUtf8Char(str, pos, cp) &&
        ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) ||
         (cp >= 0x3040 && cp <= 0x30FF)))
      return true;
  }
  return false;
}

bool IsDirtyAlbumName(const std::string& album)
{
  std::string lower = album;
  StringUtils::ToLower(lower);
  return lower.find("chris wang") != std::string::npos ||
         lower.find("ripped") != std::string::npos ||
         lower.find("(sacd)") != std::string::npos ||
         album.find("原創") != std::string::npos ||
         album.find("原创") != std::string::npos ||
         album.find("原抓") != std::string::npos;
}

std::string NormalizeXmlGenre(const std::string& genre)
{
  std::string trimmed = genre;
  StringUtils::Trim(trimmed);
  if (trimmed.empty())
    return "";
  std::string key = trimmed;
  StringUtils::ToLower(key);

  // Whitelist of canonical SACD genres (same names as audiodecoder.sacd album_genre[]) and common
  // metabase aliases. Anything else (e.g. group labels like "▲(SACD)女歌") is ignored.
  static const std::map<std::string, std::string> aliases = {
    {"adult contemporary", "Adult Contemporary"},
    {"alternative rock", "Alternative Rock"},
    {"children's music", "Children's Music"},
    {"classical", "Classical"}, {"classic", "Classical"}, {"古典", "Classical"},
    {"contemporary christian", "Contemporary Christian"},
    {"country", "Country"}, {"乡村", "Country"},
    {"dance", "Dance"}, {"舞曲", "Dance"},
    {"easy listening", "Easy Listening"}, {"轻音乐", "Easy Listening"},
    {"erotic", "Erotic"},
    {"folk", "Folk"}, {"民谣", "Folk"},
    {"gospel", "Gospel"},
    {"hip hop", "Hip Hop"},
    {"jazz", "Jazz"}, {"爵士", "Jazz"},
    {"latin", "Latin"},
    {"musical", "Musical"},
    {"new age", "New Age"}, {"新世纪", "New Age"},
    {"opera", "Opera"},
    {"operetta", "Operetta"},
    {"pop music", "Pop Music"}, {"pop", "Pop Music"}, {"流行", "Pop Music"},
    {"rap", "RAP"},
    {"reggae", "Reggae"},
    {"rock music", "Rock Music"}, {"rock", "Rock Music"}, {"摇滚", "Rock Music"},
    {"rhythm & blues", "Rhythm & Blues"},
    {"sound effects", "Sound Effects"},
    {"sound track", "Sound Track"}, {"soundtrack", "Sound Track"}, {"原声", "Sound Track"},
    {"spoken word", "Spoken Word"},
    {"world music", "World Music"}, {"world", "World Music"}, {"世界音乐", "World Music"},
    {"blues", "Blues"},
  };
  auto it = aliases.find(key);
  return it != aliases.end() ? it->second : "";
}

// Kodiex v1.0.4: decode UTF-16 (LE/BE) XML bytes to UTF-8.
std::string SacdXmlUtf16ToUtf8(const std::string& data, bool littleEndian)
{
  auto byte = [&data](size_t idx) { return static_cast<unsigned char>(data[idx]); };
  const size_t size = data.size();
  std::string utf8;
  size_t i = 0;
  while (i + 1 < size)
  {
    uint32_t code = littleEndian ? (byte(i) | (byte(i + 1) << 8)) : ((byte(i) << 8) | byte(i + 1));
    i += 2;
    if (code >= 0xD800 && code <= 0xDBFF && i + 1 < size)
    {
      uint32_t low = littleEndian ? (byte(i) | (byte(i + 1) << 8)) : ((byte(i) << 8) | byte(i + 1));
      if (low >= 0xDC00 && low <= 0xDFFF)
      {
        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        i += 2;
      }
    }
    if (code < 0x80)
      utf8.push_back(static_cast<char>(code));
    else if (code < 0x800)
    {
      utf8.push_back(static_cast<char>(0xC0 | (code >> 6)));
      utf8.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
    else if (code < 0x10000)
    {
      utf8.push_back(static_cast<char>(0xE0 | (code >> 12)));
      utf8.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      utf8.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
    else
    {
      utf8.push_back(static_cast<char>(0xF0 | (code >> 18)));
      utf8.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
      utf8.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      utf8.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
  }
  return utf8;
}

// Kodiex v1.0.4: metabase XML files may be UTF-8, UTF-16 or a legacy single-byte encoding
// (e.g. GBK written by Windows tools). Normalise the whole file to UTF-8 before parsing.
std::string SacdXmlToUtf8(const std::string& data)
{
  const size_t size = data.size();
  const unsigned char* bytes = reinterpret_cast<const unsigned char*>(data.data());
  if (size >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
    return data.substr(3);
  if (size >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
    return SacdXmlUtf16ToUtf8(data.substr(2), true);
  if (size >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
    return SacdXmlUtf16ToUtf8(data.substr(2), false);
  if (CUtf8Utils::isValidUtf8(data))
    return data;
  std::string utf8;
  g_charsetConverter.unknownToUTF8(data, utf8);
  return utf8;
}

void ParseSacdMetabaseXml(const std::string& xmlPath, std::map<int, SacdXmlTrack>& out)
{
  XFILE::CFile file;
  if (!file.Open(xmlPath))
    return;
  int64_t len = file.GetLength();
  if (len <= 0 || len > 64 * 1024 * 1024)
  {
    file.Close();
    return;
  }
  std::string content(static_cast<size_t>(len), '\0');
  ssize_t readBytes = file.Read(&content[0], len);
  file.Close();
  if (readBytes <= 0)
    return;
  content.resize(static_cast<size_t>(readBytes));

  content = SacdXmlToUtf8(content);

  CXBMCTinyXML doc;
  if (!doc.Parse(content, TIXML_ENCODING_UTF8) || !doc.RootElement())
    return;

  auto readTracks = [](TiXmlElement* parent, std::map<int, SacdXmlTrack>& map)
  {
    for (TiXmlElement* tr = parent->FirstChildElement("track"); tr != nullptr;
         tr = tr->NextSiblingElement("track"))
    {
      int idAttr = 0;
      tr->QueryIntAttribute("id", &idAttr);
      std::map<std::string, std::string> meta;
      for (TiXmlElement* m = tr->FirstChildElement("meta"); m != nullptr;
           m = m->NextSiblingElement("meta"))
      {
        const char* name = m->Attribute("name");
        const char* value = m->Attribute("value");
        if (name && value)
        {
          std::string key = name;
          StringUtils::ToUpper(key);
          meta[key] = value;
        }
      }
      int num = meta.count("TRACKNUMBER") ? atoi(meta["TRACKNUMBER"].c_str()) : 0;
      if (num <= 0)
        num = idAttr;
      if (num <= 0 || map.count(num) > 0)
        continue;

      auto trim = [](const std::string& v) {
        std::string copy = v;
        StringUtils::Trim(copy);
        return copy;
      };
      SacdXmlTrack t;
      t.title = trim(meta.count("TITLE") ? meta["TITLE"] : "");
      t.artist = trim(meta.count("ARTIST") ? meta["ARTIST"] : "");
      t.albumArtist = trim(meta.count("ALBUM ARTIST") ? meta["ALBUM ARTIST"] : "");
      t.album = trim(meta.count("ALBUM") ? meta["ALBUM"] : "");
      t.genre = trim(meta.count("GENRE") ? meta["GENRE"] : "");
      map[num] = t;
    }
  };

  for (TiXmlElement* store = doc.RootElement()->FirstChildElement("store"); store != nullptr;
       store = store->NextSiblingElement("store"))
    readTracks(store, out);
  readTracks(doc.RootElement(), out);
}

bool GetSacdXmlTrack(const std::string& xmlPath, int trackNum, SacdXmlTrack& out)
{
  static std::mutex cacheMutex;
  static std::string cachedPath;
  static std::map<int, SacdXmlTrack> cachedMap;

  std::lock_guard<std::mutex> lock(cacheMutex);
  if (cachedPath != xmlPath)
  {
    std::map<int, SacdXmlTrack> parsed;
    ParseSacdMetabaseXml(xmlPath, parsed);
    cachedMap = std::move(parsed);
    cachedPath = xmlPath;
  }
  auto it = cachedMap.find(trackNum);
  if (it == cachedMap.end())
    return false;
  out = it->second;
  return true;
}

void ApplySacdXmlFallback(const std::string& fileName, MUSIC_INFO::CMusicInfoTag& tag)
{
  if (!StringUtils::EndsWithNoCase(fileName, ".sacdstream"))
    return;

  std::string containerDir = URIUtils::GetDirectory(fileName);
  URIUtils::RemoveSlashAtEnd(containerDir);
  if (!StringUtils::EndsWithNoCase(containerDir, ".iso") &&
      !StringUtils::EndsWithNoCase(containerDir, ".sacd"))
    return;

  std::string xmlPath = URIUtils::ReplaceExtension(containerDir, ".xml");

  int index = 0;
  std::string base = URIUtils::GetFileName(fileName);
  size_t dot = base.find_last_of('.');
  size_t dash = base.find_last_of('-');
  if (dash != std::string::npos && dot != std::string::npos && dash < dot)
    index = atoi(base.substr(dash + 1).c_str());
  if (index <= 0)
    index = tag.GetTrackNumber();

  SacdXmlTrack xm;
  if (index <= 0 || !GetSacdXmlTrack(xmlPath, index, xm))
    return;

  // Kodiex v1.0.4: title is only replaced when the embedded title is romanized/pinyin/empty
  // (no Chinese or kana), but album/artist/album artist/genre are repaired independently so
  // discs that already carry Chinese/Japanese embedded titles still get a dirty album name
  // cleaned up and missing album artist / genre filled from the XML.
  bool titleFromXml = !xm.title.empty() && !HasAsianScript(tag.GetTitle());
  if (titleFromXml)
    tag.SetTitle(xm.title);

  std::string artist = xm.artist.empty() ? xm.albumArtist : xm.artist;
  if (!artist.empty() &&
      (tag.GetArtistString().empty() || !HasAsianScript(tag.GetArtistString())))
    tag.SetArtist(artist);

  std::string albumArtist = xm.albumArtist.empty() ? xm.artist : xm.albumArtist;
  if (!albumArtist.empty() &&
      (tag.GetAlbumArtistString().empty() || !HasAsianScript(tag.GetAlbumArtistString())))
    tag.SetAlbumArtist(albumArtist);

  if (titleFromXml || tag.GetAlbum().empty() || IsDirtyAlbumName(tag.GetAlbum()))
  {
    std::string album = xm.album;
    if (album.empty() || IsDirtyAlbumName(album))
    {
      std::string stem = URIUtils::GetFileName(containerDir);
      size_t p = stem.find_last_of('.');
      if (p != std::string::npos)
        stem = stem.substr(0, p);
      size_t sep = stem.find(" - ");
      if (sep != std::string::npos)
        stem = stem.substr(sep + 3);
      StringUtils::Trim(stem);
      album = stem;
    }
    std::string lowerAlbum = album;
    StringUtils::ToLower(lowerAlbum);
    if (!album.empty() && lowerAlbum.find("sacd") == std::string::npos)
      album += " (SACD)";
    if (!album.empty())
      tag.SetAlbum(album);
  }

  if (tag.GetGenre().empty())
  {
    std::string genre = NormalizeXmlGenre(xm.genre);
    if (!genre.empty())
      tag.SetGenre(genre);
  }
}
} // namespace


CAudioDecoder::CAudioDecoder(const AddonInfoPtr& addonInfo)
  : IAddonInstanceHandler(ADDON_INSTANCE_AUDIODECODER, addonInfo)
{
  m_CodecName = addonInfo->Type(ADDON_AUDIODECODER)->GetValue("@name").asString();
  m_strExt = m_CodecName + "stream";
  m_hasTags = addonInfo->Type(ADDON_AUDIODECODER)->GetValue("@tags").asBoolean();

  // Create all interface parts independent to make API changes easier if
  // something is added
  m_struct.props = new AddonProps_AudioDecoder();
  m_struct.toKodi = new AddonToKodiFuncTable_AudioDecoder();
  m_struct.toAddon = new KodiToAddonFuncTable_AudioDecoder();
}

CAudioDecoder::~CAudioDecoder()
{
  DestroyInstance();

  delete m_struct.props;
  delete m_struct.toKodi;
  delete m_struct.toAddon;
}

bool CAudioDecoder::CreateDecoder()
{
  m_struct.toKodi->kodiInstance = this;
  return CreateInstance(&m_struct) == ADDON_STATUS_OK;
}

bool CAudioDecoder::Init(const CFileItem& file, unsigned int filecache)
{
  if (!m_struct.toAddon->init)
    return false;

  /// for replaygain
  /// @todo About audio decoder in most cases Kodi's one not work, add fallback
  /// to use addon if this fails. Need API change about addons music info tag!
  CTagLoaderTagLib tag;
  tag.Load(file.GetDynPath(), XFILE::CMusicFileDirectory::m_tag, NULL);

  int channels = -1;
  int sampleRate = -1;
  AudioEngineDataFormat addonFormat = AUDIOENGINE_FMT_INVALID;

  bool ret = m_struct.toAddon->init(&m_struct, file.GetDynPath().c_str(), filecache, &channels,
                                    &sampleRate, &m_bitsPerSample, &m_TotalTime, &m_bitRate,
                                    &addonFormat, &m_channel);
  if (ret)
  {
    if (channels <= 0 || sampleRate <= 0 || addonFormat == AUDIOENGINE_FMT_INVALID)
    {
      CLog::Log(LOGERROR,
                "CAudioDecoder::{} - Addon '{}' returned true without set of needed values",
                __func__, ID());
      return false;
    }

    m_format.m_dataFormat = Interface_AudioEngine::TranslateAEFormatToKodi(addonFormat);
    m_format.m_sampleRate = sampleRate;
    if (m_channel)
    {
      CAEChannelInfo layout;
      for (unsigned int ch = 0; ch < AUDIOENGINE_CH_MAX; ++ch)
      {
        if (m_channel[ch] == AUDIOENGINE_CH_NULL)
          break;
        layout += Interface_AudioEngine::TranslateAEChannelToKodi(m_channel[ch]);
      }

      m_format.m_channelLayout = layout;
    }
    else
      m_format.m_channelLayout = CAEUtil::GuessChLayout(channels);
  }

  return ret;
}

int CAudioDecoder::ReadPCM(uint8_t* buffer, int size, int* actualsize)
{
  if (!m_struct.toAddon->read_pcm)
    return 0;

  return m_struct.toAddon->read_pcm(&m_struct, buffer, size, actualsize);
}

bool CAudioDecoder::Seek(int64_t time)
{
  if (!m_struct.toAddon->seek)
    return false;

  m_struct.toAddon->seek(&m_struct, time);
  return true;
}

bool CAudioDecoder::Load(const std::string& fileName,
                         MUSIC_INFO::CMusicInfoTag& tag,
                         EmbeddedArt* art)
{
  if (!m_struct.toAddon->read_tag)
    return false;

  AUDIO_DECODER_INFO_TAG* cTag = new AUDIO_DECODER_INFO_TAG(); // allocate by his size
  bool ret = m_struct.toAddon->read_tag(&m_struct, fileName.c_str(), cTag);
  if (ret)
  {
    tag.SetTitle(cTag->title);
    tag.SetArtist(cTag->artist);
    tag.SetAlbum(cTag->album);
    tag.SetAlbumArtist(cTag->album_artist);
    tag.SetType(cTag->media_type);
    tag.SetGenre(cTag->genre);
    tag.SetDuration(cTag->duration);
    tag.SetTrackNumber(cTag->track);
    tag.SetDiscNumber(cTag->disc);
    tag.SetDiscSubtitle(cTag->disc_subtitle);
    tag.SetTotalDiscs(cTag->disc_total);
    tag.SetReleaseDate(cTag->release_date);
    tag.SetLyrics(cTag->lyrics);
    tag.SetSampleRate(cTag->samplerate);
    tag.SetNoOfChannels(cTag->channels);
    tag.SetBitRate(cTag->bitrate);
    tag.SetComment(cTag->comment);
    ApplySacdXmlFallback(fileName, tag);
    tag.SetLoaded(true);
  }

  delete cTag;

  return ret;
}

int CAudioDecoder::GetTrackCount(const std::string& strPath)
{
  if (!m_struct.toAddon->track_count)
    return 0;

  int result = m_struct.toAddon->track_count(&m_struct, strPath.c_str());

  if (result > 1)
  {
    if (m_hasTags)
    {
      if (!Load(strPath, XFILE::CMusicFileDirectory::m_tag, nullptr))
        return 0;
    }
    else
      XFILE::CMusicFileDirectory::m_tag.SetTitle(CURL(strPath).GetFileNameWithoutPath());
    XFILE::CMusicFileDirectory::m_tag.SetLoaded(true);
  }

  return result;
}

} /* namespace ADDON */
