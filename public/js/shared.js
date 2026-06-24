// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 creations

async function ping() {
	const status = document.getElementById("status");
	try {
		const res = await fetch("/api/v1/health");
		if (!res.ok) throw new Error("bad status");
		const body = await res.json();
		status.textContent = "ok - maat " + (body.version || "");
	} catch (err) {
		status.textContent = "offline";
	}
}

ping();
