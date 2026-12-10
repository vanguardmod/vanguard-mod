#-----------------------------------------------------------------
# Install OmniBot
#-----------------------------------------------------------------

message(STATUS "Installing Omni-Bot")
# Note: used archive (20MB) doesn't contain incomplete nav- and other unwanted files
if(UNIX AND NOT APPLE)
	set(ETLEGACY_OMNIBOT_ARCHIVE "omnibot-linux-latest.tar.gz")
	set(ETLEGACY_OMNIBOT_ARCHIVE_URL "https://mirror.etlegacy.com/omnibot/omnibot-linux-latest.tar.gz")
elseif(APPLE)
	set(ETLEGACY_OMNIBOT_ARCHIVE "omnibot-macos-latest.tar.gz")
	set(ETLEGACY_OMNIBOT_ARCHIVE_URL "https://mirror.etlegacy.com/omnibot/omnibot-macos-latest.tar.gz")
elseif(WIN32)
	set(ETLEGACY_OMNIBOT_ARCHIVE "omnibot-windows-latest.zip")
	set(ETLEGACY_OMNIBOT_ARCHIVE_URL "https://mirror.etlegacy.com/omnibot/omnibot-windows-latest.zip")
else()
	message(WARNING "Platform not supported for Omni-Bot")
	return()
endif()

set(ETLEGACY_OMNIBOT_DL_URL "${ETLEGACY_OMNIBOT_ARCHIVE_URL}")

#file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/legacy")

LEG_DOWNLOAD(
	"Omni-Bot archive"
	${ETLEGACY_OMNIBOT_DL_URL}
	"${CMAKE_CURRENT_BINARY_DIR}/${MODNAME}/${ETLEGACY_OMNIBOT_ARCHIVE}"
	FALSE
	"${CMAKE_CURRENT_BINARY_DIR}/${MODNAME}"
	"${CMAKE_CURRENT_BINARY_DIR}/${MODNAME}/omni-bot"
)

message(STATUS "Adding Omni-Bot to installer scripts")
install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/${MODNAME}/omni-bot/"
	DESTINATION "${INSTALL_DEFAULT_MODDIR}/${MODNAME}/omni-bot"
	DIRECTORY_PERMISSIONS OWNER_WRITE OWNER_READ OWNER_EXECUTE GROUP_READ WORLD_READ
)

# VANGUARD: our Omni-Bot nav overlay (assets/omni-bot/nav/, provenance in
# assets/omni-bot/PROVENANCE.md), installed into the same et/nav/ AFTER
# the package above. install() rules run in the order they are declared,
# so a same-named package file is overwritten by ours - the same order as
# the server ZIP (.github/workflows/build-all.yml) and scripts/bootstrap.sh,
# so a CMake install / CPack package carries the same waypoints a release
# does (e.g. adlernest_hns).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/omni-bot/nav")
	message(STATUS "Adding VanguardMod Omni-Bot nav overlay to installer scripts")
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets/omni-bot/nav/"
		DESTINATION "${INSTALL_DEFAULT_MODDIR}/${MODNAME}/omni-bot/et/nav"
		DIRECTORY_PERMISSIONS OWNER_WRITE OWNER_READ OWNER_EXECUTE GROUP_READ WORLD_READ
	)
endif()
