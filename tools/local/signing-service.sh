#!/bin/bash

# Copy signing-service.conf.example to signing-service.conf and set the
# service base URL on one line. An explicit environment override wins.
signing_config="$(dirname "${BASH_SOURCE[0]}")/signing-service.conf"
if [[ -z "${SIGNING_SERVICE_URL:-}" && -f "$signing_config" ]]; then
    SIGNING_SERVICE_URL=$(<"$signing_config")
    SIGNING_SERVICE_URL=${SIGNING_SERVICE_URL%$'\r'}
fi
unset signing_config

if [[ ! ${SIGNING_SERVICE_URL:-} =~ [^[:space:]] ]]; then
    echo "Missing signing service URL. Set SIGNING_SERVICE_URL or copy tools/local/signing-service.conf.example to tools/local/signing-service.conf and edit the URL." >&2
    return 1
fi
export SIGNING_SERVICE_URL=${SIGNING_SERVICE_URL%/}
