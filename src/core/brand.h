// The working name of the market. Change it here (and in assets/) once the final name is known.
#pragma once

namespace mk {

const char* const MARKET_ID = "market";                       // folder in applications/ and system/config/
const char* const SIGNED_COMMENT_PREFIX = "market catalog ";  // + serial, see openCatalog

// The published catalogue; its signature is at the same address + ".minisig".
const char* const CATALOG_URL =
    "https://raw.githubusercontent.com/misko903/pocketbook-market/main/catalog/catalog.json";

}  // namespace mk
