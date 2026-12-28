# Server-permitted guest sessions

Enable **Settings → Connection → Guest servers** to use a signed-out identity
with a compatible server that explicitly accepts self-signed authentication.
The native adapter targets Windows Bedrock 1.26.71.1 and protocol 2259. It
refuses other versions or changed instruction bytes.

## Current account

Guest selection reads the native Microsoft login predicate used by Minecraft's
account UI. Signed-in or unavailable state preserves native authentication.
The cached onlineAuth flag is not an account-state indicator: it may remain 1
while signed out. A confirmed signed-out profile can use the permitted native
guest path after fresh server approval. Account state, endpoint and request
flags are checked again after discovery.

The new account-state guard and per-connection ID rotation have offline
regression checks; fresh signed-in and signed-out server rejoins are pending.

## Server permission

Before each setup, Nickel reads the selected DNS, IPv4 or IPv6 endpoint and
requests `/v1/join` at its selected port. Permission requires protocol 2259,
boolean `onlineAuth` and `selfSignedAuth`, and `selfSignedAuth=true`. Both
authentication modes may be enabled together. Missing or invalid permission
leaves the original setup in use. Local single-player setup is excluded.

HTTPS is attempted first. HTTP at the same endpoint is allowed only after a
TLS or connection failure without response headers. A denial, redirect,
malformed body or read failure after an HTTPS response stops discovery.
Each request has a 1500 ms cancellation timer, a 4096-byte response limit,
and disabled redirects, cookies and automatic credentials. Exact URL policies
keep the ordinary community API allowlist intact.

The game stores its resolved peer address separately from the original
hostname. Discovery preserves the original authority for TLS SNI and
certificate validation. Confirmation pins both names and the port, and is
rechecked before selecting the native SELF_SIGNED branch. The caller's setup
flags are restored when the original function returns.

Numeric loopback connections use their peer IP as the discovery authority.
Saved display labels such as a port number cannot replace the loopback host.

## Identity envelope

The existing game generator owns the identity, key material, JWT and fingerprint
signatures. After successful native generation, Nickel fills an empty provider
domain with the standard `self` label. The signed assertion, protocol,
fingerprints and string capacity are retained.

This operation requires a recognized caller and result layout, protocol
`default`, a fresh confirmation within 30 seconds, the same endpoint and native
auth object, auth mode 2, matching identity tokens, and unchanged session
generation. New setup, disabling the feature or a native access fault clears
permission. Tokens and persistent identifiers are never written to logs.

The server validates the normal handshake, signatures and account policy.
A successful capability probe or a received disconnect message does not prove
that the player entered a world.

## Player name

The 1.26.71.1 guest adapter fills an empty client self-signed xname from the
active profile used by the game's ThirdPartyName getter. It reads the live
profile through the same verified accessors. The original JSON constructor
then consumes the name before the game performs normal signing.

The fallback requires fresh server permission, the same endpoint, the native
client serializer call and an empty original name. Existing names, host calls
and unconfirmed connections retain their original value. Unexpected accessor
or serializer bytes leave the fallback unavailable. A read fault stops it.
Signed tokens, keys, fingerprints and verification results are not edited.

## Verification

The guest checks cover host validation, changed endpoints, mixed server
permission, invalid JSON, HTTPS denial, transport fallback, session lifetime,
and byte-for-byte preservation of signed data. The profile-name checks cover
short and heap-backed names, existing names and fallback conditions. The HTTPS
tests cover exact URL policy and retain the original community API behavior.
The account checks use synthetic profiles.

The implementation was exercised on Windows 1.26.71.1 against a local PMMP
instance with Xbox authentication disabled. The server recorded an
unauthenticated player login and completed spawning. The name-source observer
confirmed that a nonempty xname matched ThirdPartyName. The user also
confirmed successful entry into the public server after the name fallback.
Account selection and sign-out require owner-operated
interactive validation as described in [accounts.md](accounts.md).
