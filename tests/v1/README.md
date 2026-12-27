# OLSRd v1 regression checks

Run `tests/v1/run.sh` with Bash and a C compiler on Linux or macOS.
An optional argument selects a separate source tree, e.g. an OpenWrt
directory after the package prepare step and application of its patches.
With OpenWrt patch 102, the duplicate test also checks the large forward
jump limit. No router, root privileges or private data are required.

The tests include the production C files to exercise internal handlers.
Unused sections are discarded by the linker. Fixtures supply neighbors,
timer callbacks, network events and system calls that would otherwise
change host state. The HTTP test opens an ephemeral IPv4 loopback listener.
The hosts test uses a temporary directory and a process-local file size
limit. ARP and Netlink tests are Linux-only and simulate kernel replies.

These tests do not start a daemon or install routes. Test an actual package
under OpenWrt separately, including interface churn and plugin startup.
