// OpenBFME. GPL-3.0.

#include "GodotDevice/GodotRetailFileSystem.h"
#include "GodotDevice/GodotW3DMaterial.h"
#include "Common/PathIO.h"
#include "Common/BfmeGame.h"
#include "Common/GameEdition.h"
#include <cstdlib>
#include "Libraries/WWVegas/WW3D2/assetmgr.h"
#include "GameEngineDevice/Win32Device/Common/FolderArchiveFile.h"

#include "Common/RetailArchivePolicy.h"
#include "Common/BuildVersion.h"
#include "Common/ArchiveFile.h"
#include "GameClient/UserDataFolder.h"
#include "Common/ModEngineFeatures.h"
#include "Common/MD5.h"
#include "GameNetwork/MapPackage.h"
#include "GameNetwork/ProfileIdentity.h"
#include "GameClient/MapUtil.h"
#include "GameClient/GameText.h"
#include "GameClient/UserDataFolder.h"
#include <algorithm>
#include <filesystem>
#include <set>
#include <memory>
#include "GameNetwork/ProfileIdentity.h"
#include "GameClient/UserDataFolder.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <chrono>
#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include "GameClient/OptionPreferences.h"
#include <godot_cpp/classes/os.hpp>
#include "GameEngineDevice/Win32Device/Common/Win32BIGFileSystem.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

namespace godot
{

String applicationDataDir()
{
	OS *os = OS::get_singleton();
	return os->has_feature("mobile") ? os->get_user_data_dir() : os->get_data_dir();
}

namespace
{

String toGodot(const std::string &s)
{
	return String::utf8(s.c_str(), (int64_t)s.size());
}

std::string toNative(const String &s)
{
	CharString utf8 = s.utf8();
	return std::string(utf8.get_data(), (size_t)utf8.length());
}

// lane MOD-5: the user maps folder of a RotWK install (the user data folder that its gi.dat names in the device's application data folder, then
// RW 0x70254F's "Maps"); "" + `error` when the install's gi.dat cannot be read
std::string userMapFolderOf(const std::string &rotwkRoot, std::string &error)
{
	const std::string userData = UserDataFolder::userDataFolderOfInstall(rotwkRoot, toNative(applicationDataDir()), '/', nullptr, &error);
	return userData.empty() ? std::string() : UserDataFolder::userMapFolder(userData);
}
}

RetailFileSystem::RetailFileSystem() = default;
RetailFileSystem::~RetailFileSystem() = default;

String RetailFileSystem::content_signature() const
{
 String identity = m_bfme1 ? "bfme1" : "rotwk";
 for (const auto &archive : m_mountedArchives) identity += String::utf8((archive.canonicalPath + ":" + archive.md5 + "\n").c_str());
 return identity.sha256_text();
}

void RetailFileSystem::_bind_methods()
{
 ClassDB::bind_method(D_METHOD("install_library_map", "path", "root"), &RetailFileSystem::install_library_map, DEFVAL(String("user://installed-maps")));
 ClassDB::bind_method(D_METHOD("installed_maps", "root"), &RetailFileSystem::installed_maps, DEFVAL(String("user://installed-maps")));
 ClassDB::bind_method(D_METHOD("map_package", "key"), &RetailFileSystem::map_package);
 ClassDB::bind_method(D_METHOD("install_map_package", "bytes", "key", "root"), &RetailFileSystem::install_map_package, DEFVAL(String("user://installed-maps")));
 ClassDB::bind_method(D_METHOD("inspect_library_map", "path", "preview"), &RetailFileSystem::inspect_library_map, DEFVAL(false));
 ClassDB::bind_method(D_METHOD("content_signature"), &RetailFileSystem::content_signature);
	ClassDB::bind_method(D_METHOD("mount_bfme2_path", "root"), &RetailFileSystem::mount_bfme2_path);
	ClassDB::bind_method(D_METHOD("mount_bfme1_path", "root"), &RetailFileSystem::mount_bfme1_path);
	ClassDB::bind_method(D_METHOD("is_bfme1"), &RetailFileSystem::is_bfme1);
	ClassDB::bind_method(D_METHOD("mount_retail"), &RetailFileSystem::mount_retail);
	ClassDB::bind_method(D_METHOD("mount_aotr_path", "path"), &RetailFileSystem::mount_aotr_path);
	ClassDB::bind_method(D_METHOD("mount_retail_paths", "rotwk", "bfme2"), &RetailFileSystem::mount_retail_paths); // RELEASE-1
	ClassDB::bind_method(D_METHOD("create_bfme2_shell"), &RetailFileSystem::create_bfme2_shell);
	ClassDB::bind_method(D_METHOD("is_mounted"), &RetailFileSystem::is_mounted);
	ClassDB::bind_method(D_METHOD("is_shell_source"), &RetailFileSystem::is_shell_source);
	ClassDB::bind_method(D_METHOD("install_root"), &RetailFileSystem::install_root);
	ClassDB::bind_method(D_METHOD("file_exists", "path"), &RetailFileSystem::file_exists);
	ClassDB::bind_method(D_METHOD("read_file", "path"), &RetailFileSystem::read_file);
	ClassDB::bind_method(D_METHOD("get_archive_for_file", "path"), &RetailFileSystem::get_archive_for_file);
	ClassDB::bind_method(D_METHOD("compatibility_checksums"), &RetailFileSystem::compatibility_checksums);
	ClassDB::bind_method(D_METHOD("get_last_error"), &RetailFileSystem::get_last_error);
	ClassDB::bind_method(D_METHOD("get_loose_files"), &RetailFileSystem::get_loose_files);
	ClassDB::bind_method(D_METHOD("get_user_map_folder"), &RetailFileSystem::get_user_map_folder); // lane MOD-5
	ClassDB::bind_method(D_METHOD("set_mods", "paths"), &RetailFileSystem::set_mods); // MODS-1
	ClassDB::bind_method(D_METHOD("get_mods"), &RetailFileSystem::get_mods);
	ClassDB::bind_method(D_METHOD("get_mod_report"), &RetailFileSystem::get_mod_report);
	ClassDB::bind_method(D_METHOD("get_file_sources", "path"), &RetailFileSystem::get_file_sources);
	ClassDB::bind_method(D_METHOD("set_asset_packs", "folders"), &RetailFileSystem::set_asset_packs); // SDK-0
	ClassDB::bind_method(D_METHOD("get_asset_pack_report"), &RetailFileSystem::get_asset_pack_report); // SDK-1b
	ClassDB::bind_method(D_METHOD("set_install_mod", "folder"), &RetailFileSystem::set_install_mod); // MODS-2
	ClassDB::bind_method(D_METHOD("set_install_mods", "folders"), &RetailFileSystem::set_install_mods);
	ClassDB::bind_method(D_METHOD("set_mod_engines", "md5s"), &RetailFileSystem::set_mod_engines); // MODS-3
}

Dictionary RetailFileSystem::set_asset_packs(const PackedStringArray &folders)
{
	AssetPacks packs;
	std::vector<std::string> errors;
	for (int64_t i = 0; i < folders.size(); ++i)
	{
		packs.addPack(toNative(folders[i]), errors);
	}
	Dictionary d;
	PackedStringArray e, names, notes;
	for (const std::string &s : errors)
	{
		e.push_back(toGodot(s));
		UtilityFunctions::push_error("RetailFileSystem: ", toGodot(s));
	}
	if (errors.empty())
	{
		m_packs = std::move(packs); // all or nothing: a pack with an error changes nothing
		m_packLinesRead = false; // lane PROFILE-3
	}
	for (const std::string &s : m_packs.packs())
	{
		names.push_back(toGodot(s));
	}
	for (const std::string &s : m_packs.notes())
	{
		notes.push_back(toGodot(s));
	}
	d["ok"] = errors.empty();
	d["errors"] = e;
	d["packs"] = names;
	d["textures"] = (int64_t)m_packs.textureCount();
	d["models"] = (int64_t)m_packs.modelCount();
	d["notes"] = notes;
	d["not_covered"] = toGodot(AssetPacks::notCovered());
	return d;
}

std::shared_ptr<W3DTextureCache> RetailFileSystem::w3dTextureCache()
{
	if (!m_w3dTextures) m_w3dTextures = std::make_shared<W3DTextureCache>();
	return m_w3dTextures;
}

std::unique_ptr<W3DFileSource> RetailFileSystem::renderW3DSource()
{
	std::unique_ptr<W3DFileSource> base(new ArchiveW3DFileSource(*m_fs));
	if (m_packs.empty())
	{
		return base;
	}
	return std::unique_ptr<W3DFileSource>(new AssetPackW3DFileSource(std::move(base), m_packs));
}

void RetailFileSystem::set_mods(const PackedStringArray &paths)
{
	m_modArgs = paths;
}

void RetailFileSystem::set_install_mod(const String &folder)
{
	m_installModArgs.clear();
	if (!folder.is_empty())
	{
		m_installModArgs.push_back(folder);
	}
}

void RetailFileSystem::set_install_mods(const PackedStringArray &folders)
{
	m_installModArgs = folders;
}

void RetailFileSystem::set_mod_engines(const PackedStringArray &md5s)
{
	m_modEngines = md5s;
}

std::vector<std::string> RetailFileSystem::modIdentity() const
{
	std::vector<std::string> lines = m_installModReport.identity; // the install-folder mod first: it is mounted first
	lines.insert(lines.end(), m_modReport.identity.begin(), m_modReport.identity.end());
	return lines;
}

std::vector<std::string> RetailFileSystem::packIdentity() const
{
	if (m_packs.empty())
	{
		return {}; // none loaded, or suspended for this game (GameWorld::set_asset_packs_used)
	}
	if (!m_packLinesRead)
	{
		std::string why;
		if (!m_packs.identityLines(m_packLines, why))
		{
			UtilityFunctions::push_error(String("profile identity: the asset packs' lines: ") + why.c_str());
			m_packLines = { "pack-error" };
		}
		m_packLinesRead = true;
	}
	return m_packLines;
}

std::string RetailFileSystem::simulationData(std::string *error) const
{
	if (!m_mounted || !m_fs)
	{
		if (error)
		{
			*error = "simulation data: no retail mount";
		}
		return "";
	}
	std::string key;
	for (const MountedArchive &a : m_mountedArchives)
	{
		key += a.install + ":" + a.canonicalPath + " " + a.md5 + " " + std::to_string(a.size) + "\n";
	}
	for (const std::string &l : modIdentity())
	{
		key += l + "\n";
	}
	if (!m_simData.empty() && key == m_simDataKey)
	{
		return m_simData;
	}
	// a disk cache, as the archive md5s have (user://retail-md5-cache.tsv): the digest reads every INI, script, map and model, once per install
	std::string digest, warning;
	if (!SimulationData::cachedDigest(*m_fs, key, toNative(ProjectSettings::get_singleton()->globalize_path("user://simdata-cache.tsv")), digest, error,
			&warning))
	{
		return "";
	}
	if (!warning.empty())
	{
		UtilityFunctions::push_warning(warning.c_str());
	}
	m_simData = digest;
	m_simDataKey = key;
	return m_simData;
}

Dictionary RetailFileSystem::get_mod_report() const
{
	Dictionary d;
	d["mounted"] = m_modReport.ok;
	Array archives;
	for (const MountedArchive &a : m_modReport.archives)
	{
		Dictionary e;
		e["path"] = toGodot(a.canonicalPath);
		e["size"] = (int64_t)a.size;
		archives.push_back(e);
	}
	d["archives"] = archives;
	d["folder"] = toGodot(m_modReport.folderName);
	d["loose_files"] = (int64_t)m_modReport.loose.files.size();
	PackedStringArray identity, stops;
	for (const std::string &l : m_modReport.identity)
	{
		identity.push_back(toGodot(l));
	}
	for (const std::string &l : m_modReport.stops)
	{
		stops.push_back(toGodot(l));
	}
	d["identity"] = identity;
	d["stops"] = stops;
	d["install_mod"] = toGodot(m_installModReport.folderName);
	d["install_mod_archives"] = (int64_t)m_installModReport.archives.size();
	d["files_hashed"] = m_modReport.filesHashed;
	d["md5_cache_hits"] = m_modReport.md5CacheHits;
	return d;
}

PackedStringArray RetailFileSystem::get_file_sources(const String &path) const
{
	PackedStringArray out;
	if (m_fs)
	{
		for (const std::string &s : m_fs->sourcesOf(toNative(path)))
		{
			out.push_back(toGodot(s));
		}
	}
	return out;
}

namespace
{
// lane BFME2MODE-0: the developer switch's value (OPENBFME_EDITION; empty = rotwk)
std::string envEdition()
{
	const char *v = std::getenv("OPENBFME_EDITION");
	return v ? std::string(v) : std::string();
}
} // namespace

Dictionary RetailFileSystem::mount_retail()
{
	if (m_shellSource)
	{
		m_lastError = "a presentation-only BFME2 source cannot be mounted as a game file system";
		Dictionary result;
		PackedStringArray errors;
		errors.push_back(m_lastError);
		result["ok"] = false;
		result["errors"] = errors;
		return result;
	}
	PackedStringArray errors;
	std::string config = toNative(ProjectSettings::get_singleton()->globalize_path("user://install-paths.cfg"));
	std::string rotwkRoot;
	std::string bfme2Root;
	std::string error;
	// lane BFME2MODE-0: OPENBFME_EDITION=bfme2 (developer switch, docs/EDITIONS.md) mounts BFME2 1.06 alone: no RotWK install is needed
	GameEdition edition = GameEdition::RotWK201;
	if (!parseGameEdition(envEdition(), edition, &error))
	{
		errors.push_back(toGodot(error));
	}
	if (edition == GameEdition::RotWK201 && !ResolveInstallPath("ROTWK_INSTALL", config, rotwkRoot, &error))
	{
		errors.push_back(toGodot(error));
	}
	if (!ResolveInstallPath("BFME2_INSTALL", config, bfme2Root, &error))
	{
		errors.push_back(toGodot(error));
	}
	return mountFrom(rotwkRoot, bfme2Root, errors);
}

Dictionary RetailFileSystem::mount_aotr_path(const String &path)
{
	PackedStringArray errors;
	const std::string config = toNative(ProjectSettings::get_singleton()->globalize_path("user://install-paths.cfg"));
	std::string rotwk, bfme2, error;
	if (path.is_empty()) errors.push_back("Choose the Age of the Ring installation folder.");
	if (!ResolveInstallPath("ROTWK_INSTALL", config, rotwk, &error)) errors.push_back(toGodot(error));
	if (!ResolveInstallPath("BFME2_INSTALL", config, bfme2, &error)) errors.push_back(toGodot(error));
	return mountFrom(rotwk, bfme2, errors, toNative(path));
}

Dictionary RetailFileSystem::mount_retail_paths(const String &rotwk, const String &bfme2)
{
	if (m_shellSource)
	{
		m_lastError = "a presentation-only BFME2 source cannot be mounted as a game file system";
		Dictionary result;
		PackedStringArray errors;
		errors.push_back(m_lastError);
		result["ok"] = false;
		result["errors"] = errors;
		return result;
	}
	return mountFrom(toNative(rotwk), toNative(bfme2), PackedStringArray());
}

Dictionary RetailFileSystem::mount_bfme2_path(const String &root)
{
	setBfme1Mounted(false);
	m_bfme1 = false;
	m_bfme1Root.clear();
	m_installedMaps.clear();
	m_installedLoaded = false;
	m_libraryText.reset();
	// Reuse the verified BFME2 1.06 archive policy and loose-file scan,
	// without RotWK archives or its configured mods. The resulting source is
	// playable; the separate menu-only factory still marks its source read-only.
	Dictionary result = mountBfme2Shell(toNative(root));
	m_shellSource = false;
	// the install whose gi.dat names the user data folder (saves, Create-a-Hero, game.gd's "rotwk_install"): BFME2's own here, so a BFME2-only game (and
	// a packaged app that carries only BFME2) has its saves without a RotWK install
	result["rotwk_install"] = root;
        // BFME2 gameplay accepts explicit directory mods too. Hash every loose
        // file and archive in mount order so custom gameplay changes the
        // content signature.
        PackedStringArray modErrors = result["errors"];
        PackedStringArray modArguments;
        std::set<std::string> texturePaths, seenMods;
        Ref<ConfigFile> config;
        config.instantiate();
        const Error configStatus = config->load("user://mods.cfg");
        if (configStatus == OK)
        {
          const bool hd = (bool)config->get_value("mods", "hd_textures", true);
          const Array textures = config->get_value("mods", "textures_only", Array());
          for (int64_t i = 0; i < textures.size(); ++i)
            texturePaths.insert(toNative(ProjectSettings::get_singleton()->globalize_path(String(textures[i]))));
          const Array enabled = config->get_value("mods", "enabled", Array());
          for (int64_t i = 0; i < enabled.size(); ++i)
          {
            const String path = ProjectSettings::get_singleton()->globalize_path(String(enabled[i]));
            if (!hd && texturePaths.count(toNative(path))) continue;
            modArguments.push_back("--mod=" + path);
          }
        }
        else if (configStatus != ERR_FILE_NOT_FOUND)
          modErrors.push_back("Cannot read enabled mods from mods.cfg");
        for (const String &arg : OS::get_singleton()->get_cmdline_user_args())
          if (arg.begins_with("--mod=")) modArguments.push_back(arg);

        if (m_mounted) {
          for (const String &arg : modArguments) {
            if (!arg.begins_with("--mod="))
              continue;
            const std::string path =
                toNative(ProjectSettings::get_singleton()->globalize_path(
                    arg.substr(6)));
            if (!seenMods.insert(path).second) continue;
            const bool texturesOnly = texturePaths.count(path) != 0;
            std::string error;
            auto folder = std::make_unique<FolderArchiveFile>();
            if (!folder->open(path, &error)) {
              modErrors.push_back(toGodot(error));
              break;
            }
            for (auto it = folder->bigFiles().rbegin();
                 it != folder->bigFiles().rend(); ++it) {
              auto archive = m_fs->openArchiveFile(*it, &error);
              if (!archive) {
                modErrors.push_back(toGodot(error));
                break;
              }
              if (texturesOnly)
                m_fs->mountArchive(std::make_unique<TextureOnlyArchiveFile>(std::move(archive)), *it, true);
              else
                m_fs->mountArchive(std::move(archive), *it, true);
            }
            if (!modErrors.is_empty())
              break;
            if (texturesOnly)
              m_fs->mountArchive(std::make_unique<TextureOnlyArchiveFile>(std::move(folder)), path, true);
            else
              m_fs->mountArchive(std::move(folder), path, true);
          }
        }
        if (modErrors.is_empty()) {
          std::string identityError;
          if (!ProfileIdentity::captureMountedOverrides(*m_fs, m_mountedArchives, &identityError)) modErrors.push_back(toGodot(identityError));
        }
        if (!modErrors.is_empty()) {
          m_mounted = false;
          m_fs.reset();
          result["ok"] = false;
          result["errors"] = modErrors;
          m_lastError = modErrors[0];
        }
        PackedStringArray stops;
	stops.push_back("[S-5152] BFME2 1.06 gameplay loads BFME2-only data on the shared simulation; BFME2 versus RotWK runtime differences are not fully verified");
	result["stops"] = stops;
	return result;
}

Dictionary RetailFileSystem::mount_bfme1_path(const String &root)
{
	setBfme1Mounted(false);
 m_installedMaps.clear();m_installedLoaded=false;m_libraryText.reset();
	m_fs.reset();
	m_w3dTextures.reset(); // the textures belong to the files this mount resolved
	m_mounted = false;
	m_bfme1 = false;
	m_bfme1Root.clear();
	m_mountedArchives.clear();
	m_loose.clear();
	m_userMapFolder.clear();
	m_userMapError.clear();
	m_shellSource = false;
	m_installRoot.clear();
	PackedStringArray errors;
	std::string pathError;
	if (!PathIO::checkInstallPath(toNative(root), pathError))
	{
		errors.push_back(toGodot(pathError));
		Dictionary r;
		r["ok"] = false;
		r["errors"] = errors;
		return r;
	}
	auto fs = std::make_unique<Win32BIGFileSystem>();
	const auto directory = PathIO::native(toNative(root));
	std::error_code ec;
	std::vector<std::string> names;
	PackedStringArray excluded; // community PR #36 review: reported, never silently skipped (PLAN rule 7)
	for (std::filesystem::recursive_directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
	{
		if (!it->is_regular_file()) continue;
		auto extension = it->path().extension().u8string();
		std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
		if (extension != ".big") continue;
		const auto filename = it->path().filename().u8string();
		auto relative = it->path().lexically_relative(directory).u8string();
		// the AIO launcher's generated graphics overrides ("!!!*.big") are not BFME1 1.03 data: left out, and named in the report
		if (filename.rfind("!!!", 0) == 0)
		{
			excluded.push_back(toGodot(relative));
			continue;
		}
		std::replace(relative.begin(), relative.end(), '/', '\\');
		names.push_back(relative);
	}
	if (ec) errors.push_back(toGodot("Cannot read BFME1 folder '" + toNative(root) + "': " + ec.message()));
	if (names.empty()) errors.push_back("Choose a BFME1 installation containing BIG archives: " + root);
	// BFME1 Win32BIGFileSystem_loadBigFiles.cpp (0x009CDB90): descending
	// strcmp order, first mounted wins. Do not mix in BFME2/RotWK archives.
	std::vector<MountedArchive> mounted;
	Ref<ConfigFile> cache;
	cache.instantiate();
	cache->load("user://bfme1-archive-cache.cfg");
	int hashed = 0, cached = 0;
	for (const auto &name : BFMEArchiveLoadOrder(names))
	{
		if (!errors.is_empty()) break;
		auto relative = name;
		std::replace(relative.begin(), relative.end(), '\\', '/');
		const auto path = (directory / std::filesystem::u8path(relative)).u8string();
		std::string error;
		auto archive = fs->openArchiveFile(path, &error);
		if (!archive) { errors.push_back(toGodot(error)); break; }
		MountedArchive entry;
		entry.install = "bfme1";
		entry.canonicalPath = relative;
		entry.diskPath = path;
		entry.size = std::filesystem::file_size(PathIO::native(path), ec);
		const auto stamp = std::filesystem::last_write_time(PathIO::native(path), ec).time_since_epoch().count();
		const String key = toGodot(MD5::ofBytes(path.data(), path.size()));
		if (!ec && (int64_t)cache->get_value(key, "size", (int64_t)-1) == (int64_t)entry.size &&
			(int64_t)cache->get_value(key, "mtime", (int64_t)0) == stamp)
		{
			entry.md5 = toNative(cache->get_value(key, "md5", String()));
			++cached;
		}
		if (entry.md5.empty())
		{
			entry.md5 = MD5::ofFile(path, &error);
			++hashed;
			cache->set_value(key, "size", (int64_t)entry.size);
			cache->set_value(key, "mtime", (int64_t)stamp);
			cache->set_value(key, "md5", toGodot(entry.md5));
		}
		if (ec || entry.md5.empty()) { errors.push_back(toGodot("Cannot fingerprint " + path + ": " + error)); break; }
		mounted.push_back(entry);
		fs->mountArchive(std::move(archive), path, false);
	}
	for (const char *required : { "data/ini/gamedata.ini", "data/ini/playertemplate.ini", "maps/mapcache.ini", "MainMenu.apt" })
	{
		if (!fs->doesFileExist(required)) errors.push_back(toGodot(std::string("BFME1 installation is missing ") + required));
	}
	// Sol review r1: the archives must be BFME1's by the same test every gate uses (isBfme1Data: its legend without BFME2's expansion legend), so the
	// client paths (bfme1Mounted) and the parsing / simulation (the data) never select different games
	if (errors.is_empty() && !isBfme1Data(*fs))
	{
		errors.push_back("not BFME1 data: Data\\INI\\Default\\SubsystemLegend.ini without SubsystemLegendExpansion1.ini is required (a BFME2 / RotWK install mounts with mount_retail)");
	}
	// BFME1 stores these files below lang/<language>; its file-system search
	// exposes them at the root. Build a transient view of the same bytes so
	// all existing UI readers see the selected language consistently.
	if (errors.is_empty())
	{
		std::vector<std::pair<std::string, std::vector<std::uint8_t>>> languageFiles;
		for (const char *name : {"headertemplate.ini", "language.ini"})
		{
			if (fs->doesFileExist(name)) continue;
			std::vector<std::uint8_t> bytes;
			std::string error;
			if (!fs->readFile(std::string("lang/english/") + name, bytes, &error)) { errors.push_back(toGodot(error)); break; }
			languageFiles.emplace_back(name, std::move(bytes));
		}
		if (!languageFiles.empty() && errors.is_empty())
		{
			auto bytes = std::make_shared<std::vector<std::uint8_t>>();
			auto be32 = [&](std::uint32_t value) { for (int i = 3; i >= 0; --i) bytes->push_back((std::uint8_t)(value >> (i * 8))); };
			std::uint32_t header = 16, total = 16;
			for (const auto &file : languageFiles) header += 9 + file.first.size();
			total = header;
			for (const auto &file : languageFiles) total += file.second.size();
			bytes->insert(bytes->end(), {'B', 'I', 'G', 'F'});
			// BIG's length word is little-endian; directory words are big-endian.
			for (int i = 0; i < 4; ++i) bytes->push_back((std::uint8_t)(total >> (i * 8)));
			be32(languageFiles.size()); be32(header);
			std::uint32_t offset = header;
			for (const auto &file : languageFiles)
			{
				be32(offset); be32(file.second.size());
				bytes->insert(bytes->end(), file.first.begin(), file.first.end()); bytes->push_back(0);
				offset += file.second.size();
			}
			for (const auto &file : languageFiles) bytes->insert(bytes->end(), file.second.begin(), file.second.end());
			std::string error;
			auto view = fs->openArchiveFromMemory("bfme1-language-view.big", bytes, &error);
			if (!view) errors.push_back(toGodot(error));
			else fs->mountArchive(std::move(view), "bfme1-language-view.big", false);
		}
	}
	if (errors.is_empty())
	{
		m_fs = std::move(fs);
		m_mountedArchives = std::move(mounted);
		m_mounted = true;
		m_bfme1 = true;
		m_bfme1Root = toNative(root);
		setBfme1Mounted(true); // the client paths (Common/BfmeGame.h); the model / texture layout comes from the archives themselves
	}
	m_lastError = errors.is_empty() ? String() : String(errors[0]);
	Dictionary result;
	result["ok"] = m_mounted;
	result["errors"] = errors;
	result["game"] = "bfme1";
	result["excluded_archives"] = excluded;
	PackedStringArray stops;
	for (const std::string &l : bfme1StopLines())
	{
		stops.push_back(toGodot(l));
	}
	result["stops"] = stops; // S-5017
	result["archives_hashed"] = hashed;
	result["md5_cache_hits"] = cached;
	if (m_mounted) cache->save("user://bfme1-archive-cache.cfg");
	result["ui_theme"] = "bfme1";
	result["bfme1_install"] = root;
	return result;
}

Dictionary RetailFileSystem::mountFrom(const std::string &rotwkRoot, const std::string &bfme2Root, PackedStringArray errors, const std::string &aotr)
{
 m_installedMaps.clear();m_installedLoaded=false;m_libraryText.reset();
	Dictionary result;
	std::string error;
	setBfme1Mounted(false); // RotWK / BFME2
	m_fs.reset();
	m_w3dTextures.reset(); // the textures belong to the files this mount resolved
	m_mounted = false;
	m_bfme1 = false;
	m_bfme1Root.clear();
	m_mountedArchives.clear();
	m_loose.clear();
	m_userMapFolder.clear();
	m_userMapError.clear();
	m_shellSource = false;
	m_installRoot.clear();
	m_modReport = ModMountReport();
	m_installModReport = ModMountReport();
	{
		// lane MODS-3: the mod's engine features, before anything is parsed (Common/ModEngineFeatures.h); an unknown game binary fails the mount
		std::vector<std::string> engines;
		for (int64_t i = 0; i < m_modEngines.size(); ++i)
		{
			engines.push_back(toNative(m_modEngines[i]));
		}
		std::string engineError;
		if (!ModEngineFeatures::activate(engines, &engineError))
		{
			ModEngineFeatures::reset();
			errors.push_back(toGodot(engineError));
		}
		for (const std::string &p : ModEngineFeatures::activeProfiles())
		{
			UtilityFunctions::print("RetailFileSystem: mod engine profile: ", toGodot(p));
		}
		for (const std::string &l : ModEngineFeatures::stopLines())
		{
			UtilityFunctions::print("RetailFileSystem: ", toGodot(l));
		}
	}

	// lane BFME2MODE-0: the developer switch OPENBFME_EDITION=bfme2 mounts BFME2 1.06's archives alone (docs/EDITIONS.md); anything but rotwk / bfme2 is an
	// error. The rules stay RotWK's in Phase 0; the data decides the edition (Common/GameEdition.h isBfme2Data)
	GameEdition edition = GameEdition::RotWK201;
	if (!parseGameEdition(envEdition(), edition, &error))
	{
		errors.push_back(toGodot(error));
	}
	std::vector<RetailInstall> installs(edition == GameEdition::BFME2_106 ? 1 : 2);
	RetailInstall &bfme2Install = installs.back();
	if (edition == GameEdition::RotWK201)
	{
		installs[0].label = "rotwk";
		installs[0].root = rotwkRoot;
		if (!RetailArchivePolicy::loadBuiltin("rotwk-201", installs[0].policy, &error))
		{
			errors.push_back(toGodot(error));
		}
	}
	bfme2Install.label = "bfme2";
	bfme2Install.root = bfme2Root;
	if (!RetailArchivePolicy::loadBuiltin("bfme2-106", bfme2Install.policy, &error))
	{
		errors.push_back(toGodot(error));
	}
	result["edition"] = gameEditionName(edition);

	result["rotwk_install"] = toGodot(rotwkRoot);
	result["bfme2_install"] = toGodot(bfme2Root);

	if (errors.is_empty())
	{
		RetailMountOptions options;
		// md5 of every archive is always verified; the cache only makes repeat mounts fast.
		options.md5CachePath = toNative(ProjectSettings::get_singleton()->globalize_path("user://retail-md5-cache.tsv"));
		std::unique_ptr<Win32BIGFileSystem> fs = std::make_unique<Win32BIGFileSystem>();
		fs->setAotrProfile(!aotr.empty());
		const auto mountStart = std::chrono::steady_clock::now();
		auto elapsed = [&]() { return (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - mountStart).count(); };
		RetailMountReport report = MountRetailArchives(*fs, installs, options);
		UtilityFunctions::print("STARTUP retail verification/index: ", elapsed(), " ms; hashed=", (int64_t)report.archivesHashed, "; cached=", (int64_t)report.md5CacheHits);
		Ref<ConfigFile> wallOptions; wallOptions.instantiate();
		wallOptions->load("res://dev/wall_balance.cfg");
		Ref<ConfigFile> savedWalls; savedWalls.instantiate();
		if (savedWalls->load("user://wall_balance.cfg") == OK) wallOptions = savedWalls;
		const bool wantsTowers = aotr.empty() && (bool)wallOptions->get_value("walls","new_towers",false);
		const bool hasTowerPack = FileAccess::file_exists("res://mods/wall_towers.big");
		if (report.ok && wantsTowers && !hasTowerPack)
		{
			report.warnings.push_back("Optional wall tower assets are not included; using native wall towers.");
		}
		// lane MODS-1: the enabled mods (user://mods.cfg [mods] enabled, in load order; RotWK's -mod "<folder>" as --mod=<folder> too)
		PackedStringArray modPaths;
		bool hdTextures = true;
		std::set<std::string> texturesOnly; // mods.cfg [mods] textures_only: mods mounted as texture packs (TextureOnlyArchiveFile)
		if (!aotr.empty())
		{
			const String dependency = toGodot(aotr).get_base_dir().path_join("rotwk/#aotr_patch202.big");
			modPaths.push_back(dependency);
			modPaths.push_back(toGodot(aotr));
		}
		else
		{
			Ref<ConfigFile> modsCfg;
			modsCfg.instantiate();
			if (modsCfg->load("user://mods.cfg") == OK)
			{
				hdTextures = (bool)modsCfg->get_value("mods", "hd_textures", true);
				const Array enabled = modsCfg->get_value("mods", "enabled", Array());
				for (int64_t i = 0; i < enabled.size(); ++i)
					modPaths.push_back(String(enabled[i]));
				const Array textures = modsCfg->get_value("mods", "textures_only", Array());
				for (int64_t i = 0; i < textures.size(); ++i)
					texturesOnly.insert(toNative(ProjectSettings::get_singleton()->globalize_path(String(textures[i]))));
			}
			const PackedStringArray modArgs = OS::get_singleton()->get_cmdline_user_args();
			for (int64_t i = 0; i < modArgs.size(); ++i)
				if (modArgs[i].begins_with("--mod="))
					modPaths.push_back(modArgs[i].substr(6));
		}
		// the BFME2Lua wall tower pack stacks under the enabled mods: they mount after it and win any file both provide
		if (report.ok && wantsTowers && hasTowerPack)
		{
			const String resource = "res://mods/wall_towers.big";
			String path = ProjectSettings::get_singleton()->globalize_path(resource);
			std::error_code nativePathError;
			if (!std::filesystem::is_regular_file(toNative(path), nativePathError))
			{
				path = ProjectSettings::get_singleton()->globalize_path("user://mods/wall_towers.big");
				DirAccess::make_dir_recursive_absolute(path.get_base_dir());
				const auto bytes = FileAccess::get_file_as_bytes(resource);
				Ref<FileAccess> output = FileAccess::open(path,FileAccess::WRITE);
				if (output.is_valid() && !bytes.is_empty()) {
					output->store_buffer(bytes);
					output->close(); // the native BIG reader must see a fully written physical file
				} else {
					report.ok = false;
					report.errors.push_back("BFME2Lua wall towers: could not extract packaged tower assets to " + toNative(path));
				}
			}
			std::string problem;
			auto archive = fs->openArchiveFile(toNative(path), &problem);
			if (archive) fs->mountArchive(std::move(archive),toNative(path),true);
			else { report.ok = false; report.errors.push_back("BFME2Lua wall towers: " + problem); }
		}
		// Optional local 2.02 multiplayer map pack, generated by tools/import_rotwk_202_maps.py.
		// Mount into both views: the lobby and the world must use the same map cache and bytes.
		const String mapsResource = "res://mods/rotwk_202_maps.big";
		if (report.ok && FileAccess::file_exists(mapsResource))
		{
			String path = ProjectSettings::get_singleton()->globalize_path(mapsResource);
			std::error_code pathError;
			if (!std::filesystem::is_regular_file(toNative(path), pathError))
			{
				path = ProjectSettings::get_singleton()->globalize_path("user://mods/rotwk_202_maps.big");
				DirAccess::make_dir_recursive_absolute(path.get_base_dir());
				const auto bytes = FileAccess::get_file_as_bytes(mapsResource);
				Ref<FileAccess> output = FileAccess::open(path, FileAccess::WRITE);
				if (output.is_valid() && !bytes.is_empty())
				{
					output->store_buffer(bytes);
					output->close();
				}
				else { report.ok = false; report.errors.push_back("2.02 maps: could not extract packaged map archive"); }
			}
			auto mountMaps = [&](Win32BIGFileSystem &target) {
				std::string problem;
				auto archive = target.openArchiveFile(toNative(path), &problem);
				if (archive) target.mountArchive(std::move(archive), toNative(path), true);
				else { report.ok = false; report.errors.push_back("2.02 maps: " + problem); }
			};
			if (report.ok) mountMaps(*fs);
		}
		// lane MODS-1: the enabled mods over both views: each mod's *.big, then its loose files on top (FolderArchiveFile). A later mod overrides
		// an earlier one.
		Array modsMounted;
		std::vector<std::string> modObjectInis; // the mods' Data\INI\Object\*.ini (a GameData block there is the game's: MergeGameDataBlocks)
		if (report.ok)
		{
			for (int64_t i = 0; i < modPaths.size() && report.ok; ++i)
			{
				const std::string modPath = toNative(ProjectSettings::get_singleton()->globalize_path(modPaths[i]));
				const bool textureOnly = texturesOnly.count(modPath) != 0;
				if (textureOnly && !hdTextures)
				{
					report.warnings.push_back("texture pack " + modPath + ": disabled by the HD textures setting");
					continue;
				}
				size_t textureFiles = 0;
				Dictionary mod;
				mod["path"] = toGodot(modPath);
				mod["textures_only"] = textureOnly;
				std::error_code dirError;
				std::vector<std::string> bigs;
				size_t looseFiles = 0, skipped = 0;
				const bool isFolder = std::filesystem::is_directory(std::filesystem::u8path(modPath), dirError);
				if (!isFolder)
					bigs.push_back(modPath); // a single .big mod
				std::string problem;
				std::unique_ptr<FolderArchiveFile> loose;
				if (isFolder)
				{
					loose = std::make_unique<FolderArchiveFile>();
					if (!loose->open(modPath, &problem))
					{
						report.ok = false;
						report.errors.push_back("mod " + modPath + ": " + problem);
						break;
					}
					bigs.assign(loose->bigFiles().rbegin(), loose->bigFiles().rend()); // ascending: the first in ZH's descending order is mounted last (wins)
					looseFiles = loose->fileCount();
					skipped = loose->skippedPrograms();
					for (const std::string &p : loose->paths())
						if (!textureOnly && p.rfind("data\\ini\\object\\", 0) == 0 && p.size() > 4 && p.compare(p.size() - 4, 4, ".ini") == 0)
							modObjectInis.push_back(p);
				}
				size_t emptyBigs = 0;
				for (const std::string &big : bigs)
				{
					std::error_code sizeError;
					if (std::filesystem::file_size(std::filesystem::u8path(big), sizeError) == 0 && !sizeError)
					{
						// an empty .big holds nothing (RJ RotWK ships art\test.big and art\w3d\ar\s.big at 0 bytes): reported, not mounted
						++emptyBigs;
						report.warnings.push_back("mod " + modPath + ": " + big + " is empty (0 bytes), not mounted");
						continue;
					}
					for (Win32BIGFileSystem *target : { fs.get() })
					{
						if (!target) continue;
						auto archive = target->openArchiveFile(big, &problem);
						if (!archive)
						{
							report.ok = false;
							report.errors.push_back("mod " + modPath + ": " + problem);
							break;
						}
						if (textureOnly)
						{
							auto textures = std::make_unique<TextureOnlyArchiveFile>(std::move(archive));
							textureFiles += textures->fileCount();
							target->mountArchive(std::move(textures), big, true);
						}
						else
							target->mountArchive(std::move(archive), big, true);
					}
				}
				if (loose && report.ok && textureOnly)
				{
					auto textures = std::make_unique<TextureOnlyArchiveFile>(std::move(loose));
					textureFiles += textures->fileCount();
					fs->mountArchive(std::move(textures), modPath, true);
				}
				else if (loose && report.ok)
				{
					fs->mountArchive(std::move(loose), modPath, true);

				}
				if (!aotr.empty() && i == 0 && report.ok)
				{
					// The installed AOTR runtime includes its own 2.02 dependency.
					// Keep that layer's macro source available before the AOTR overlay.
					std::vector<std::uint8_t> definitions;
					if (!fs->readFile("data\\ini\\gamedata.ini", definitions, &problem))
					{
						report.ok = false;
						report.errors.push_back("AOTR dependency GameData: " + problem);
					}
					else
					{
						auto source = std::make_unique<MemoryArchiveFile>("AOTR dependency macro source");
						source->put("data\\ini\\openbfme_aotr_dependency_gamedata.ini", definitions);
						fs->mountArchive(std::move(source), "AOTR dependency macro source", true);
					}
				}
				mod["big_files"] = (int64_t)(bigs.size() - emptyBigs);
				mod["empty_big_files"] = (int64_t)emptyBigs;
				mod["loose_files"] = (int64_t)looseFiles;
				mod["skipped_programs"] = (int64_t)skipped;
				mod["texture_files"] = (int64_t)textureFiles;
				modsMounted.push_back(mod);
				if (textureOnly)
					report.warnings.push_back("mod " + modPath + ": texture pack, " + std::to_string(textureFiles) +
						" texture file(s) override the verified game's (not verified; its models, INI, maps and UI are not mounted)");
				else
					report.warnings.push_back("mod " + modPath + ": " + std::to_string(bigs.size() - emptyBigs) + " archive(s) and " + std::to_string(looseFiles) +
					" loose file(s) override the verified game files (not verified; " + std::to_string(skipped) + " program file(s) not mounted)");
			}
		}
		// a mod's GameData block in an object INI (RJ RotWK): one merged Data\INI\GameData.ini over both views, so every GameData reader
		// sees the rows retail applies (its later object files override GameData.ini's rows)
		if (report.ok && !modObjectInis.empty())
		{
			std::sort(modObjectInis.begin(), modObjectInis.end());
			modObjectInis.erase(std::unique(modObjectInis.begin(), modObjectInis.end()), modObjectInis.end());
			std::vector<std::pair<std::string, std::string>> blocks;
			for (const std::string &p : modObjectInis)
			{
				std::vector<std::uint8_t> bytes;
				std::string readError;
				if (!fs->readFile(p, bytes, &readError))
					continue;
				std::string text(bytes.begin(), bytes.end());
				if (!GameDataBlockRows(text).empty())
					blocks.emplace_back(p, std::move(text));
			}
			if (!blocks.empty())
			{
				std::vector<std::uint8_t> base;
				std::string readError;
				fs->readFile("data\\ini\\gamedata.ini", base, &readError);
				const std::string merged = MergeGameDataBlocks(std::string(base.begin(), base.end()), blocks);
				std::string sources;
				for (const auto &b : blocks)
					sources += (sources.empty() ? "" : ", ") + b.first;
				for (Win32BIGFileSystem *target : { fs.get() })
				{
					if (!target) continue;
					auto mem = std::make_unique<MemoryArchiveFile>("mods: merged GameData");
					mem->put("data\\ini\\gamedata.ini", std::vector<std::uint8_t>(merged.begin(), merged.end()));
					target->mountArchive(std::move(mem), "mods: merged GameData", true);
				}
				report.warnings.push_back("mods: Data\\INI\\GameData.ini merged with the GameData block of " + sources + " (RotWK reads GameData from any INI)");
			}
		}
		if (report.ok) {
			std::string identityError;
			if (!ProfileIdentity::captureMountedOverrides(*fs, report.mounted, &identityError)) {
				report.ok = false;
				report.errors.push_back("mod identity: " + identityError);
			}
		}
		result["mods"] = modsMounted;
		for (const std::string &e : report.errors)
		{
			errors.push_back(toGodot(e));
		}
		Array mounted;
		for (const MountedArchive &m : report.mounted)
		{
			Dictionary d;
			d["install"] = toGodot(m.install);
			d["path"] = toGodot(m.canonicalPath);
			d["disk_path"] = toGodot(m.diskPath);
			d["size"] = (int64_t)m.size;
			mounted.push_back(d);
		}
		PackedStringArray excluded;
		for (const std::string &e : report.excludedFound)
		{
			excluded.push_back(toGodot(e));
		}
		PackedStringArray warnings;
		for (const std::string &w : report.warnings)
		{
			warnings.push_back(toGodot(w));
			UtilityFunctions::push_warning("RetailFileSystem: ", toGodot(w));
		}
		result["warnings"] = warnings;
		PackedStringArray stops; // lane MODS-2 (S-5302)
		for (const std::string &l : report.stops)
		{
			stops.push_back(toGodot(l));
		}
		result["stops"] = stops;
		result["archives_hashed"] = report.archivesHashed;
		result["md5_cache_hits"] = report.md5CacheHits;
		result["mounted"] = mounted;
		result["excluded_found"] = excluded;
		PackedStringArray languages; // issue #49: "<install>:<language>" (RetailMountReport::languages)
		for (const std::string &l : report.languages)
		{
			languages.push_back(toGodot(l));
		}
		result["languages"] = languages;
		if (report.ok && !m_installModArgs.is_empty())
		{
			// lane MODS-2: an install-folder mod: the file system the merged game folder would give (Common/ModMount.h MountInstallOverlay)
			std::unique_ptr<Win32BIGFileSystem> merged = std::make_unique<Win32BIGFileSystem>();
			ModMountOptions overlayOptions;
			overlayOptions.md5CachePath = toNative(ProjectSettings::get_singleton()->globalize_path("user://mod-md5-cache.tsv"));
			for (const ModEngineFeatures::LeftOutArchive &l : ModEngineFeatures::leftOutArchives()) // lane MODS-3: activated above
			{
				overlayOptions.leftOut.emplace_back(l.path, l.why);
			}
			std::vector<std::string> folders;
			for (int64_t i = 0; i < m_installModArgs.size(); ++i)
			{
				folders.push_back(toNative(m_installModArgs[i]));
			}
			m_installModReport = MountInstallOverlay(*merged, report, folders, overlayOptions);
			for (const std::string &e : m_installModReport.errors)
			{
				errors.push_back(toGodot(e));
			}
			for (const std::string &l : m_installModReport.notes)
			{
				UtilityFunctions::print("RetailFileSystem: ", toGodot(l));
			}
			for (const std::string &l : m_installModReport.stops)
			{
				UtilityFunctions::print("RetailFileSystem: ", toGodot(l));
			}
			if (m_installModReport.ok)
			{
				fs = std::move(merged);
			}
			else
			{
				report.ok = false; // the mod the player asked for, or nothing (never retail instead)
			}
		}
		if (report.ok && !report.unverifiedLanguage.empty())
		{
			// PR #77: language archives no pin covers were mounted: the texts of the warning the game shows once per install (scripts/release/release.gd)
			Dictionary warning;
			Array archives;
			for (const UnverifiedLanguageArchive &a : report.unverifiedLanguage)
			{
				Dictionary d;
				d["install"] = toGodot(a.install);
				d["path"] = toGodot(RetailPrintableText(a.path));
				d["language"] = toGodot(RetailPrintableText(a.language));
				d["md5"] = toGodot(a.md5);
				d["size"] = (int64_t)a.size;
				archives.push_back(d);
			}
			warning["archives"] = archives;
			warning["message"] = toGodot(RetailLanguageWarningText(report.unverifiedLanguage));
			warning["details"] = toGodot(RetailLanguageWarningDetails(report.unverifiedLanguage, BuildVersion::versionLine()));
			warning["signature"] = toGodot(RetailLanguageWarningSignature(report.unverifiedLanguage));
			result["unverified_language"] = warning;
		}
		if (report.ok)
		{
			m_fs = std::move(fs);
			m_mounted = true;
			m_installRoot = bfme2Root;
			m_mountedArchives = m_installModReport.ok ? m_installModReport.merged : report.mounted; // MP-1 (MODS-2: the merged order of an install mod)
			// PLAN rule 7 / stop S-039: loose map files in the install folders are contamination; they are
			// reported by the mount and by every map build, never read.
			const auto scanStart = elapsed();
			std::string scanError;
			// lane BFME2MODE-0: the mounted installs only (BFME2 1.06 alone under OPENBFME_EDITION=bfme2)
			std::vector<std::pair<std::string, std::string>> scanned = { { "rotwk", rotwkRoot }, { "bfme2", bfme2Root } };
			if (edition == GameEdition::BFME2_106)
			{
				scanned.erase(scanned.begin());
			}
			if (!LooseFileScan::scanInstalls(scanned, m_loose, &scanError))
			{
				errors.push_back(toGodot("loose file scan: " + scanError));
				m_fs.reset();
						m_mounted = false;
			}
			UtilityFunctions::print("STARTUP loose file scan: ", elapsed() - scanStart, " ms");
			for (const LooseFileFinding &f : m_loose)
			{
				UtilityFunctions::push_warning("RetailFileSystem: ", toGodot(f.line));
			}
			// lane MOD-5: the user maps folder, the one folder the archive file system reads from disk (RW 0xA149A2's local step)
			if (m_fs)
			{
				m_userMapFolder = userMapFolderOf(edition == GameEdition::BFME2_106 ? bfme2Root : rotwkRoot, m_userMapError); // BFME2MODE-0: that game's maps folder
				m_fs->setLocalFolder(m_userMapFolder);
				if (!m_userMapError.empty())
				{
					UtilityFunctions::push_warning("RetailFileSystem: no user maps folder: ", toGodot(m_userMapError));
				}
			}
		}
		// lane MODS-1: the -mod operands over the verified retail set (RW 0x7BAA44 runs after the archives are mounted)
		if (m_mounted && !m_modArgs.is_empty())
		{
			mountMods(rotwkRoot, errors);
		}
		// lane SDK-1: the asset packs' models against the files they replace in the mounted set (game and mods): a model that does not keep
		// the original's skeleton is left out with a note; a pack model that is not a W3D file stops the start (AssetPacks::checkModels)
		if (m_mounted && !m_packs.empty())
		{
			ArchiveW3DFileSource mounted(*m_fs);
			std::vector<std::string> packErrors;
			const bool modelsOk = m_packs.checkModels(mounted, packErrors);
			m_packLinesRead = false; // lane PROFILE-3: the misfits are left out now
			if (!modelsOk)
			{
				for (const std::string &e : packErrors)
				{
					errors.push_back(toGodot(e));
				}
				m_fs.reset();
				m_mounted = false;
			}
			PackedStringArray notes;
			for (const std::string &n : m_packs.notes())
			{
				notes.push_back(toGodot(n));
			}
			result["asset_pack_notes"] = notes;
		}
	}

	result["mod"] = get_mod_report();
	result["loose_files"] = get_loose_files();
	result["user_map_folder"] = toGodot(m_userMapFolder);
	if (!m_userMapError.empty())
	{
		result["user_map_error"] = toGodot(m_userMapError);
	}
	result["ok"] = m_mounted;
	result["errors"] = errors;
	m_lastError = errors.is_empty() ? String() : errors[0];
	for (int64_t i = 0; i < errors.size(); ++i)
	{
		UtilityFunctions::push_error("RetailFileSystem: ", errors[i]);
	}
	return result;
}

void RetailFileSystem::mountMods(const std::string &rotwkRoot, PackedStringArray &errors)
{
	// the user data folder of a relative -mod path (RW 0x6427C8 = GlobalData + 0x1244, set by RW 0x644148 from the install's gi.dat leaf name)
	std::string userData;
	{
		std::vector<std::uint8_t> bytes;
		std::ifstream in(std::filesystem::u8path(rotwkRoot + "/gi.dat"), std::ios::binary);
		if (in)
		{
			bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
			std::string leafError;
			const std::string leaf = UserDataFolder::leafName(bytes, &leafError);
			if (!leaf.empty())
			{
				userData = UserDataFolder::userDataFolder(toNative(applicationDataDir()), leaf, '/');
			}
		}
	}
	ModOperand operand;
	bool ok = true;
	for (int64_t i = 0; i < m_modArgs.size(); ++i)
	{
		std::string error;
		if (!ParseModArgument(toNative(m_modArgs[i]), userData, operand, &error))
		{
			errors.push_back(toGodot(error));
			ok = false;
		}
	}
	if (ok)
	{
		ModMountOptions options;
		options.md5CachePath = toNative(ProjectSettings::get_singleton()->globalize_path("user://mod-md5-cache.tsv"));
		options.rotwkInstallRoot = rotwkRoot;
		m_modReport = MountRetailMod(*m_fs, operand, options);
		for (const std::string &e : m_modReport.errors)
		{
			errors.push_back(toGodot(e));
		}
		for (const std::string &w : m_modReport.warnings)
		{
			UtilityFunctions::push_warning("RetailFileSystem: ", toGodot(w));
		}
		for (const std::string &l : m_modReport.stops)
		{
			UtilityFunctions::print("RetailFileSystem: ", toGodot(l));
		}
		ok = m_modReport.ok;
	}
	if (!ok)
	{
		// a mod that cannot be mounted fails the whole mount: playing retail data instead would be a silent fallback
		m_fs.reset();
		m_mounted = false;
		m_mountedArchives.clear();
		m_modReport = ModMountReport();
	}
}

Ref<RetailFileSystem> RetailFileSystem::create_bfme2_shell()
{
	if (!m_mounted || m_shellSource)
	{
		m_lastError = m_shellSource ? "a presentation-only source cannot create another shell source" : "the normal retail file system is not mounted";
		return Ref<RetailFileSystem>();
	}
	if (m_installRoot.empty())
	{
		m_lastError = "the mounted retail file system has no BFME2 install root";
		return Ref<RetailFileSystem>();
	}
	Ref<RetailFileSystem> shell;
	shell.instantiate();
	const Dictionary report = shell->mountBfme2Shell(m_installRoot);
	if (!(bool)report.get("ok", false))
	{
		m_lastError = shell->get_last_error();
		return Ref<RetailFileSystem>();
	}
	return shell;
}

Dictionary RetailFileSystem::mountBfme2Shell(const std::string &bfme2Root)
{
	Dictionary result;
	PackedStringArray errors;
	m_fs.reset();
	m_w3dTextures.reset(); // the textures belong to the files this mount resolved
	m_mounted = false;
	m_shellSource = false;
	m_installRoot.clear();
	m_loose.clear();
	m_userMapFolder.clear();
	m_userMapError.clear();
	m_mountedArchives.clear();

	RetailInstall install;
	install.label = "bfme2";
	install.root = bfme2Root;
	std::string error;
	if (!RetailArchivePolicy::loadBuiltin("bfme2-106", install.policy, &error))
	{
		errors.push_back(toGodot(error));
	}
	result["bfme2_install"] = toGodot(bfme2Root);
	if (errors.is_empty())
	{
		RetailMountOptions options;
		options.md5CachePath = toNative(ProjectSettings::get_singleton()->globalize_path("user://retail-md5-cache.tsv"));
		auto fs = std::make_unique<Win32BIGFileSystem>();
		RetailMountReport report = MountRetailArchives(*fs, { install }, options);
		for (const std::string &e : report.errors)
		{
			errors.push_back(toGodot(e));
		}
		Array mounted;
		for (const MountedArchive &a : report.mounted)
		{
			Dictionary d;
			d["install"] = toGodot(a.install);
			d["path"] = toGodot(a.canonicalPath);
			d["disk_path"] = toGodot(a.diskPath);
			d["size"] = (int64_t)a.size;
			mounted.push_back(d);
		}
		result["mounted"] = mounted;
		result["archives_hashed"] = report.archivesHashed;
		result["md5_cache_hits"] = report.md5CacheHits;
		PackedStringArray excluded;
		for (const std::string &e : report.excludedFound)
		{
			excluded.push_back(toGodot(e));
		}
		result["excluded_found"] = excluded;
		PackedStringArray languages; // issue #49: "<install>:<language>" (RetailMountReport::languages)
		for (const std::string &l : report.languages)
		{
			languages.push_back(toGodot(l));
		}
		result["languages"] = languages;
		PackedStringArray warnings;
		for (const std::string &w : report.warnings)
		{
			warnings.push_back(toGodot(w));
			UtilityFunctions::push_warning("RetailFileSystem: ", toGodot(w));
		}
		result["warnings"] = warnings;
		if (report.ok)
		{
			std::string scanError;
			if (!LooseFileScan::scanInstalls({ { "bfme2", bfme2Root } }, m_loose, &scanError))
			{
				errors.push_back(toGodot("loose file scan: " + scanError));
			}
			if (errors.is_empty())
			{
				m_fs = std::move(fs);
				m_mounted = true;
				m_shellSource = true;
				m_installRoot = bfme2Root;
				m_mountedArchives = report.mounted;
			}
		}
	}
	result["loose_files"] = get_loose_files();
	result["ok"] = m_mounted;
	result["errors"] = errors;
	m_lastError = errors.is_empty() ? String() : String(errors[0]);
	for (int64_t i = 0; i < errors.size(); ++i)
	{
		UtilityFunctions::push_error("RetailFileSystem: ", errors[i]);
	}
	return result;
}

String RetailFileSystem::install_root() const
{
	return toGodot(m_bfme1 ? m_bfme1Root : m_installRoot);
}

ArchiveFileSystem *RetailFileSystem::archive_fs() const
{
	return m_fs.get();
}

ArchiveFileSystem *RetailFileSystem::menu_archive_fs() const
{
	return m_fs.get(); // compatibility accessor; presentation uses its own RetailFileSystem source
}

Array RetailFileSystem::get_loose_files() const
{
	Array out;
	for (const LooseFileFinding &f : m_loose)
	{
		Dictionary d;
		d["install"] = toGodot(f.install);
		d["path"] = toGodot(f.file.relativePath);
		d["size"] = (int64_t)f.file.size;
		d["line"] = toGodot(f.line);
		out.push_back(d);
	}
	return out;
}

bool RetailFileSystem::existsNative(const std::string &path) const
{
	return m_fs && m_fs->doesFileExist(path);
}

ArchiveFileSystem *RetailFileSystem::archive()
{
	return m_fs.get();
}

bool RetailFileSystem::readBytes(const std::string &path, std::vector<uint8_t> &out, std::string *error)
{
	if (!m_fs)
	{
		if (error)
		{
			*error = "retail archives are not mounted";
		}
		return false;
	}
	return m_fs->readFile(path, out, error);
}

bool RetailFileSystem::mapsFolder(bool userMap, std::string &out, std::string *error) const
{
	if (!userMap)
	{
		out = "maps";
		return true;
	}
	out = m_userMapFolder;
	if (out.empty() && error)
	{
		*error = "no user maps folder: " + (m_userMapError.empty() ? std::string("only the RotWK 2.01 mount has one") : m_userMapError);
	}
	return !out.empty();
}

String RetailFileSystem::get_user_map_folder() const
{
	return toGodot(m_userMapFolder);
}

bool RetailFileSystem::file_exists(const String &path) const
{
	return existsNative(toNative(path));
}

Dictionary RetailFileSystem::compatibility_checksums() const
{
    std::string error;
    const auto files = ProfileIdentity::fileChecksums(m_mountedArchives, &error);
    Dictionary out;
    out["error"] = toGodot(error);
    Array rows;
    for (const auto &file : files) {
        Array row; row.push_back(toGodot(file.path)); row.push_back(toGodot(file.checksum)); row.push_back((int64_t)file.size);
        rows.push_back(row);
    }
    out["files"] = rows;
    return out;
}

String RetailFileSystem::get_archive_for_file(const String &path) const
{
	if (!m_fs)
	{
		return String();
	}
	return toGodot(m_fs->getArchiveFilenameForFile(toNative(path)));
}

PackedByteArray RetailFileSystem::read_file(const String &path)
{
	PackedByteArray bytes;
	std::vector<uint8_t> data;
	std::string error;
	if (!readBytes(toNative(path), data, &error))
	{
		m_lastError = toGodot(error);
		UtilityFunctions::push_error("RetailFileSystem: ", m_lastError);
		return bytes;
	}
	bytes.resize((int64_t)data.size());
	if (!data.empty())
	{
		memcpy(bytes.ptrw(), data.data(), data.size());
	}
	return bytes;
}

Dictionary RetailFileSystem::get_asset_pack_report() const
{
	Dictionary out;
	Array packs;
	for (const std::string &name : m_packs.packs())
	{
		Dictionary p;
		Array misfits;
		for (const AssetPacks::Refusal &r : m_packs.misfits())
		{
			if (r.pack != name)
				continue;
			Dictionary d;
			d["file"] = toGodot(r.relative);
			d["why"] = toGodot(r.why);
			misfits.push_back(d);
		}
		p["name"] = toGodot(name);
		p["misfits"] = misfits;
		packs.push_back(p);
	}
	out["packs"] = packs;
	return out;
}

std::vector<std::string> RetailFileSystem::installOverlayFolders() const
{
	std::vector<std::string> out;
	if (m_mounted)
		for (int64_t i = 0; i < m_installModArgs.size(); ++i)
			out.push_back(toNative(m_installModArgs[i]));
	return out;
}

} // namespace godot

// OpenBFME browser feature: an isolated virtual name prevents library files from
// shadowing installed maps or entering the lobby's MapCache-based playable list.
namespace {
class LibraryPreviewArchive : public ArchiveFile {
public:
 FolderArchiveFile folder;
 std::map<std::string, std::string> source;
 std::string identity;
 bool readFile(const std::string &path, std::vector<uint8_t> &out, std::string *error) override {
  auto it=source.find(FolderArchiveFile::key(path));
  if(it==source.end()) { if(error)*error="Library preview file is absent: "+path; return false; }
  return folder.readFile(it->second,out,error);
 }
 std::string getName() const override { return identity; }
 std::string getPath() const override { return folder.getPath(); }
 bool isIdentityEnforced() const override { return false; }
};
}

godot::Dictionary godot::RetailFileSystem::inspect_library_map(const String &path, bool preview)
{
 return inspectMapFolder(path, preview, false);
}

namespace {
// Map transfer: the package of the folder of `mapPath` (its .map and every sidecar; another .map of the folder is left out, as install_library_map does)
bool folderPackage(const std::string &mapPath, std::vector<uint8_t> &out, std::string &id, std::string *error)
{
 FolderArchiveFile folder;
 const std::filesystem::path p=std::filesystem::u8path(mapPath);
 if(!folder.open(p.parent_path().u8string(),error))return false;
 const std::string own=FolderArchiveFile::key(p.filename().u8string());
 std::vector<MapPackage::File> files;
 for(const auto &source:folder.paths()) {
  if(source.find('\\')==std::string::npos && source.size()>4 && source.compare(source.size()-4,4,".map")==0 && source!=own)continue;
  MapPackage::File f;f.name=source;
  if(!folder.readFile(source,f.bytes,error))return false;
  files.push_back(std::move(f));
 }
 if(!MapPackage::encode(std::move(files),out,error))return false;
 id=MapPackage::id(out);
 return true;
}
}

godot::Dictionary godot::RetailFileSystem::inspectMapFolder(const String &path, bool preview, bool contentKey)
{
 Dictionary result; result["ok"]=false;
 auto fail=[&](const std::string &error) { result["error"]=toGodot(error); return result; };
 if(!m_fs)return fail("Retail archives are not mounted");
 auto file=FileAccess::open(path,FileAccess::READ);
 if(file.is_null())return fail("Cannot read library map: "+toNative(path));
 auto data=file->get_buffer(file->get_length());
 std::vector<uint8_t> bytes(data.ptr(),data.ptr()+data.size());
 LoadedMap map; std::string error;
 if(!MapReader::load(bytes,toNative(path),MapReadOptions(),map,&error))return fail(error);
 // Include sidecar modification times in the alias, so feature caches also expire
 // when a library map's own INI or assets change.
 auto archive=std::make_unique<LibraryPreviewArchive>();
 if(!archive->folder.open(toNative(path.get_base_dir()),&error))return fail(error);
 String identity=path+String(":")+FileAccess::get_sha256(path);
 for(const auto &source:archive->folder.paths()) {
  String disk=path.get_base_dir().path_join(toGodot(source).replace("\\","/"));
  identity+=toGodot(source)+String::num_uint64(FileAccess::get_modified_time(disk));
 }
 String alias="openbfme_library_"+identity.sha256_text();
 if(contentKey) {
  // Map transfer: the name every machine with these files gives the map (GameNetwork/MapPackage.h), so a game setup names it the same everywhere
  std::vector<uint8_t> package;std::string packageId;
  if(!folderPackage(toNative(path),package,packageId,&error))return fail(error);
  const std::string key=MapPackage::mapKey(packageId);
  alias=toGodot(key.substr(5,key.find('/',5)-5));
  result["package_id"]=toGodot(packageId);result["package_size"]=(int64_t)package.size();
 }
 result["key"]=String("maps/")+alias+String("/")+alias+String(".map");
 result["preview_name"]=alias; result["library"]=true; result["official"]=false;
 // WorldInfo keys: BFME2 MapUtil.cpp / MapCache::addMap. Strings may be
 // literal Unicode/Windows-1252 or labels in this map's map.str / game text.
 GameTextTable localText; std::vector<uint8_t> strings;
 if(archive->folder.readFile("map.str",strings,&error) && !localText.parse(strings,&error))return fail("map.str: "+error);
 auto mapText=[&](const char *key) -> String {
  const auto *value=map.chunks.worldInfo.find(key);
  if(!value)return String();
  String raw=value->type==Dict::DICT_UNICODESTRING ? String::utf16(reinterpret_cast<const char16_t *>(value->u.data()),value->u.size()) : toGodot(Windows1252ToUtf8(value->s));
  std::string label=toNative(raw.begins_with("$")?raw.substr(1):raw),text;
  if(localText.lookup(label,text))return toGodot(text);
  if(raw.begins_with("$") || raw.contains(":")) {
   if(!m_libraryText) { m_libraryText=std::make_unique<GameTextTable>(); if(!m_libraryText->loadRetail(*m_fs,&error)) { m_libraryText.reset();return raw; } }
   if(m_libraryText->lookup(label,text))return toGodot(text);
  }
  return raw;
 };
 result["name"]=mapText("mapName"); result["description"]=mapText("mapDescription");
 result["snowy"]=map.chunks.hasWorldInfo && map.chunks.worldInfo.getInt("weather")==1;
 result["content_id"]=FileAccess::get_sha256(path); result["file_size"]=data.size();
 result["path"]=path;
 Array starts;
 for(const auto &object:map.chunks.objects) {
  if(!object.isWaypoint())continue;
  for(int i=1;i<=32;++i)if(object.getWaypointName()=="Player_"+std::to_string(i)+"_Start") {
   Dictionary start; start["index"]=i-1; start["x"]=object.m_location.x; start["y"]=object.m_location.y; start["z"]=object.m_location.z; starts.push_back(start);
  }
 }
 result["starts"]=starts;result["players"]=starts.size();
 if(preview) {
  if(!m_fs)return fail("Retail archives are not mounted");
  const std::string prefix="maps\\"+toNative(alias)+"\\";
  if(!m_fs->doesFileExist(prefix+toNative(alias)+".map")) {
   archive->identity=toNative(alias);
   for(const auto &source:archive->folder.paths()) {
    // A neighboring map must not replace the selected .map.
    std::string target=source==FolderArchiveFile::key(toNative(path.get_file())) ? toNative(alias)+".map" : source;
    std::string dest=prefix+target;
    archive->source[dest]=source;
    ArchivedFileInfo info; info.m_filename=target.substr(target.find_last_of('\\')+1);
    auto sep=dest.find_last_of('\\'); archive->addFile(dest.substr(0,sep+1),&info);
   }
   m_fs->mountArchive(std::move(archive),toNative(alias),false);
  }
 }
 result["ok"]=true;return result;
}

// OpenBFME installs live in user data, never in either verified game install.
// Copy into a new staging directory, validate it, then rename before publishing.
godot::Dictionary godot::RetailFileSystem::install_library_map(const String &path, const String &root)
{
 Dictionary result;result["ok"]=false;
 auto fail=[&](const String &error){result["error"]=error;return result;};
 auto inspected=inspect_library_map(path,false);
 if(!bool(inspected.get("ok",false)))return inspected;
 if(int(inspected["players"])<2)return fail("This map has fewer than two player starts.");
 // Load existing imports before adding this one, avoiding a duplicate on the first catalog read.
 installed_maps(root);
 String installRoot=m_bfme1 && root=="user://installed-maps" ? String("user://bfme1-installed-maps") : root;
 String destination=ProjectSettings::get_singleton()->globalize_path(installRoot).path_join(String(inspected["content_id"]));
 String target=destination.path_join(path.get_file());
 std::error_code ec;
 if(!FileAccess::file_exists(target) && !FileAccess::file_exists(destination.path_join(path.get_file().to_lower()))) {
  const std::string staging=toNative(destination)+".installing";
  std::filesystem::create_directories(std::filesystem::u8path(staging),ec);
  if(ec)return fail(toGodot(ec.message()));
  FolderArchiveFile folder;std::string error;
  if(!folder.open(toNative(path.get_base_dir()),&error))return fail(toGodot(error));
  for(const auto &source:folder.paths()) {
   String rel=toGodot(source).replace("\\","/");
   if(rel.get_extension().to_lower()=="map" && rel!=path.get_file().to_lower())continue;
   // Resolve the real filename case on case-sensitive disks through the archive.
   std::vector<uint8_t> bytes;
   if(!folder.readFile(source,bytes,&error))return fail(toGodot(error));
   String out=toGodot(staging).path_join(rel);
   if(DirAccess::make_dir_recursive_absolute(out.get_base_dir())!=OK)return fail("Cannot create installed map directory.");
   auto file=FileAccess::open(out,FileAccess::WRITE);
   if(file.is_null())return fail("Cannot write installed map file.");
   PackedByteArray buffer;buffer.resize(bytes.size());if(!bytes.empty())memcpy(buffer.ptrw(),bytes.data(),bytes.size());file->store_buffer(buffer);
  }
  // FolderArchiveFile normalizes names to lower case.
  target=destination.path_join(path.get_file().to_lower());
  auto staged=inspectMapFolder(toGodot(staging).path_join(path.get_file().to_lower()),false,true);
  if(!bool(staged.get("ok",false)))return staged;
  std::filesystem::rename(std::filesystem::u8path(staging),std::filesystem::u8path(toNative(destination)),ec);
  if(ec)return fail(toGodot(ec.message()));
 }
 if(!FileAccess::file_exists(target))target=destination.path_join(path.get_file().to_lower());
 result=inspectMapFolder(target,true,true);
 if(!bool(result.get("ok",false)))return result;
 result["library"]=false;result["installed"]=true;
 for(int64_t i=0;i<m_installedMaps.size();++i)if(String(Dictionary(m_installedMaps[i])["key"])==String(result["key"]))return result;
 m_installedMaps.push_back(result);return result;
}

godot::Array godot::RetailFileSystem::installed_maps(const String &directory)
{
 if(!m_installedLoaded) {
  m_installedLoaded=true;
  String installRoot=m_bfme1 && directory=="user://installed-maps" ? String("user://bfme1-installed-maps") : directory;
  String root=ProjectSettings::get_singleton()->globalize_path(installRoot);
  auto dir=DirAccess::open(root);
  if(dir.is_valid())for(const String &folder:dir->get_directories()) {
   if(folder.ends_with(".installing"))continue;
   auto files=DirAccess::open(root.path_join(folder));if(files.is_null())continue;
   for(const String &name:files->get_files())if(name.get_extension().to_lower()=="map") {
    auto entry=inspectMapFolder(root.path_join(folder).path_join(name),true,true);
    if(bool(entry.get("ok",false))) { entry["library"]=false;entry["installed"]=true;m_installedMaps.push_back(entry); }
    else UtilityFunctions::push_warning("Installed map: ",entry.get("error",String()));
   }
  }
 }
 return m_installedMaps;
}

bool godot::RetailFileSystem::mapPackageBytes(const std::string &key, std::vector<uint8_t> &out, std::string *error)
{
 // only a map installed here by its package key (a retail or archive map is every player's: never sent)
 if(MapPackage::keyDigest(key).empty()) { if(error)*error="not a transferable map: "+key; return false; }
 for(const Variant &value:installed_maps()) {
  Dictionary d=value;
  if(toNative(String(d["key"]))!=key)continue;
  std::string id;
  if(!folderPackage(toNative(String(d["path"])),out,id,error))return false;
  if(!MapPackage::idMatchesKey(id,key)) { if(error)*error="the installed map changed on disk since it was listed: "+key; return false; }
  return true;
 }
 if(error)*error="this player has no installed map "+key;
 return false;
}

godot::PackedByteArray godot::RetailFileSystem::map_package(const String &key)
{
 std::vector<uint8_t> bytes;std::string error;
 PackedByteArray out;
 if(!mapPackageBytes(toNative(key),bytes,&error)) { UtilityFunctions::push_warning("map_package: ",toGodot(error)); return out; }
 out.resize((int64_t)bytes.size());if(!bytes.empty())memcpy(out.ptrw(),bytes.data(),bytes.size());
 return out;
}

godot::Dictionary godot::RetailFileSystem::install_map_package(const PackedByteArray &data, const String &key, const String &root)
{
 Dictionary result;result["ok"]=false;
 auto fail=[&](const std::string &error){result["error"]=toGodot(error);return result;};
 std::vector<uint8_t> bytes(data.ptr(),data.ptr()+data.size());
 const std::string id=MapPackage::id(bytes);
 if(!MapPackage::idMatchesKey(id,toNative(key)))return fail("the received map does not match the game's map (its contents hash to "+id.substr(0,32)+")");
 std::vector<MapPackage::File> files;std::string error;
 if(!MapPackage::decode(bytes,files,&error))return fail(error);
 installed_maps(root);
 for(const Variant &value:m_installedMaps)if(String(Dictionary(value)["key"])==key) { Dictionary d=value; d["ok"]=true; return d; }
 String installRoot=m_bfme1 && root=="user://installed-maps" ? String("user://bfme1-installed-maps") : root;
 const String destination=ProjectSettings::get_singleton()->globalize_path(installRoot).path_join(toGodot(id));
 const std::filesystem::path staging=std::filesystem::u8path(toNative(destination)+".installing");
 std::error_code ec;
 std::filesystem::remove_all(staging,ec);
 std::filesystem::create_directories(staging,ec);
 if(ec)return fail("cannot create "+staging.u8string()+": "+ec.message());
 for(const MapPackage::File &f:files) {
  std::string rel=f.name;std::replace(rel.begin(),rel.end(),'\\','/');
  const std::filesystem::path out=staging/std::filesystem::u8path(rel);
  std::filesystem::create_directories(out.parent_path(),ec);
  if(ec)return fail("cannot create "+out.parent_path().u8string()+": "+ec.message());
  auto file=FileAccess::open(toGodot(out.u8string()),FileAccess::WRITE);
  if(file.is_null())return fail("cannot write "+out.u8string());
  PackedByteArray buffer;buffer.resize((int64_t)f.bytes.size());if(!f.bytes.empty())memcpy(buffer.ptrw(),f.bytes.data(),f.bytes.size());
  file->store_buffer(buffer);file->close();
 }
 const String mapFile=toGodot(MapPackage::mapFileName(files));
 auto staged=inspectMapFolder(toGodot(staging.u8string()).path_join(mapFile),false,true);
 if(!bool(staged.get("ok",false)))return staged;
 if(String(staged["key"])!=key)return fail("the installed files name another map: "+toNative(String(staged["key"])));
 std::filesystem::remove_all(std::filesystem::u8path(toNative(destination)),ec);
 std::filesystem::rename(staging,std::filesystem::u8path(toNative(destination)),ec);
 if(ec)return fail("cannot publish the map: "+ec.message());
 result=inspectMapFolder(destination.path_join(mapFile),true,true);
 if(!bool(result.get("ok",false)))return result;
 result["library"]=false;result["installed"]=true;result["received"]=true;
 m_installedMaps.push_back(result);
 return result;
}

void godot::RetailFileSystem::append_installed_maps(std::vector<MapCacheEntry> &maps)
{
 for(const Variant &value:installed_maps()) {
  Dictionary d=value;MapCacheEntry entry;
  entry.name=toNative(String(d["key"]));entry.rawName=entry.name;
  auto name=String(d["name"]).utf16();entry.displayName.assign(name.get_data(),name.length());
  if(entry.displayName.empty())entry.displayName=u"Untitled map";
  auto description=String(d["description"]).utf16();entry.description.assign(description.get_data(),description.length());
  entry.numPlayers=int(d["players"]);entry.isMultiplayer=entry.numPlayers>=2;
  entry.fileSize=int64_t(d.get("file_size",0));
  Array starts=d["starts"];
  for(const Variant &start:starts) {Dictionary p=start;Coord3D point;point.x=double(p["x"]);point.y=double(p["y"]);point.z=double(p["z"]);entry.startPositions[int(p["index"])+1]=point;}
  auto found=std::find_if(maps.begin(),maps.end(),[&](const MapCacheEntry &map){return map.name==entry.name;});
  if(found==maps.end())maps.push_back(std::move(entry));else *found=std::move(entry);
 }
}
