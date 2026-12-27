# Copies an HTML page, replacing "?v=dev" in its asset URLs by a hash of all
# the site's assets. Browsers cache each file separately (GitHub Pages: for 10
# minutes), so without this a page could mix files from two versions of the site.
# The scripts pass the version on to the files they load (see shell.js).
#
# Usage: cmake -DINPUT=<html> -DOUTPUT=<html> "-DASSETS=<file>|<file>..." -P VersionWebPage.cmake

string(REPLACE "|" ";" assets "${ASSETS}")
set(hashes "")
foreach(asset IN LISTS assets)
    file(SHA256 "${asset}" hash)
    string(APPEND hashes "${hash}")
endforeach()
string(SHA256 version "${hashes}")
string(SUBSTRING "${version}" 0 12 version)

file(READ "${INPUT}" content)
string(REPLACE "?v=dev" "?v=${version}" content "${content}")
file(WRITE "${OUTPUT}" "${content}")
