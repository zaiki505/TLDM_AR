#pragma once

/**
 * App version and update source.
 *
 * When you publish a new release on GitHub:
 *   1. Bump TLDM_APP_VERSION here (and VersionDisplayName / StoreVersion in Config/DefaultEngine.ini).
 *   2. Tag the GitHub release with the same number, e.g. v1.2.0, and attach the APK.
 * Installed apps compare their own version with the latest release tag on startup.
 * See docs/RELEASES.md.
 */
#define TLDM_APP_VERSION TEXT("1.1.0")
#define TLDM_UPDATE_REPO TEXT("zaiki505/TLDM-AR-app")
