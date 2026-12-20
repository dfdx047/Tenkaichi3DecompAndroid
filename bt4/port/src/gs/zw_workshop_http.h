#ifndef ZW_WORKSHOP_HTTP_H
#define ZW_WORKSHOP_HTTP_H

#include <cstddef>
#include <string>

struct ZwHttpResponse {
    int status = 0;
    std::string body;
};

/* Called from the Workshop's background thread. Redirects and oversized
   responses fail closed, so credentials and recipe buffers stay bounded. */
ZwHttpResponse ZwWorkshop_Http(const std::string &origin, const std::string &path,
                              const std::string &key, const std::string &token,
                              const std::string *post, std::size_t limit);

#endif
