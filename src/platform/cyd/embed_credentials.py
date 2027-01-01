# PlatformIO pre-build step: turns credentials.json (git-ignored, optional) into a header, so the
# board can log in to OpenSky without anyone typing a secret into its settings page.
# The header goes in the build directory, which git also ignores.
import json
import os

Import("env")  # noqa: F821 - supplied by PlatformIO


def main():
    client_id, client_secret = read_credentials(os.path.join(env.subst("$PROJECT_DIR"), "credentials.json"))
    header = (
        "#pragma once\n"
        f"constexpr const char* BUILT_IN_OPENSKY_ID = {json.dumps(client_id)};\n"
        f"constexpr const char* BUILT_IN_OPENSKY_SECRET = {json.dumps(client_secret)};\n"
    )
    folder = os.path.join(env.subst("$BUILD_DIR"), "generated")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "BuiltInCredentials.h"), "w") as f:
        f.write(header)
    env.Append(CPPPATH=[folder])


def read_credentials(path):
    if not os.path.exists(path):
        print("OpenSky: no credentials.json; using the board's settings page, or anonymous access")
        return "", ""
    try:
        with open(path) as f:
            data = json.load(f)
        found = data["clientId"], data["clientSecret"]
    except (ValueError, KeyError, TypeError):
        # Never echo the contents: they may hold the secret.
        print("WARNING: credentials.json is empty or lacks clientId and clientSecret; ignoring it")
        return "", ""
    print("OpenSky: building in credentials.json")
    return found


main()
