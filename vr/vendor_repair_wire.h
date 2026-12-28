#pragma once
// vendor_repair_wire.h - the vendor's "repair all?" window: no crash when the deal behind it changed (vr/vendor_repair.h: what and why).
namespace vendorrepair {
void Install();   // the update thread, every second until it is in or this build does not have it
}
