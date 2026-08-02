(() => {
  "use strict";

  const API_BASE = "/api";
  const TOKEN_KEY = "fincore_token";
  const ADMIN_TOKEN_KEY = "fincore_admin_token";

  let currentInfo = null;
  let lastStatement = [];

  // ---------------- API helper ----------------
  async function api(path, { method = "GET", body, token } = {}) {
    const headers = { "Content-Type": "application/json" };
    const authToken = token !== undefined ? token : localStorage.getItem(TOKEN_KEY);
    if (authToken) headers["Authorization"] = "Bearer " + authToken;

    const res = await fetch(API_BASE + path, {
      method,
      headers,
      body: body ? JSON.stringify(body) : undefined,
    });

    let data;
    try {
      data = await res.json();
    } catch (e) {
      throw new Error("Malformed response from server");
    }

    if (data.status !== "success") {
      throw new Error(data.message || "Request failed");
    }
    return data;
  }

  // ---------------- Toasts ----------------
  function toast(message, type = "success") {
    const stack = document.getElementById("toast-stack");
    const el = document.createElement("div");
    el.className = "toast " + type;
    el.textContent = message;
    stack.appendChild(el);
    setTimeout(() => el.remove(), 3800);
  }

  // ---------------- Formatting ----------------
  function money(value) {
    const n = Number(value || 0);
    return "₹" + n.toLocaleString("en-IN", { minimumFractionDigits: 2, maximumFractionDigits: 2 });
  }

  function maskAccountNumber(accountID) {
    if (!accountID) return "—";
    const digits = accountID.replace(/[^0-9]/g, "");
    const last4 = digits.slice(-4) || accountID.slice(-4);
    return "XXXX XXXX " + last4;
  }

  // Backend timestamps are "YYYY-MM-DD HH:MM:SS" — reformat to the Indian
  // DD-MM-YYYY convention used on bank statements.
  function formatDateIndian(timestamp) {
    if (!timestamp) return "—";
    const [datePart, timePart] = timestamp.split(" ");
    const [y, m, d] = (datePart || "").split("-");
    if (!y || !m || !d) return timestamp;
    return `${d}-${m}-${y}${timePart ? " " + timePart : ""}`;
  }

  function capitalize(s) { return s ? s.charAt(0).toUpperCase() + s.slice(1) : s; }

  function escapeHtml(str) {
    const div = document.createElement("div");
    div.textContent = str || "";
    return div.innerHTML;
  }

  function greetingForNow() {
    const hour = new Date().getHours();
    if (hour < 12) return "Good Morning";
    if (hour < 17) return "Good Afternoon";
    return "Good Evening";
  }

  // ---------------- Auth screen ----------------
  const authScreen = document.getElementById("auth-screen");
  const appShell = document.getElementById("app-shell");
  const loginForm = document.getElementById("login-form");
  const signupForm = document.getElementById("signup-form");

  document.querySelectorAll("#auth-screen .tab-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      document.querySelectorAll("#auth-screen .tab-btn").forEach((b) => b.classList.remove("active"));
      btn.classList.add("active");
      const isLogin = btn.dataset.tab === "login";
      loginForm.classList.toggle("hidden", !isLogin);
      signupForm.classList.toggle("hidden", isLogin);
    });
  });

  loginForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const form = new FormData(loginForm);
    try {
      const data = await api("/account/login", {
        method: "POST",
        token: "",
        body: { userName: form.get("userName"), password: form.get("password") },
      });
      localStorage.setItem(TOKEN_KEY, data.token);
      toast("Welcome back, " + form.get("userName") + "!");
      await enterApp();
    } catch (err) {
      toast(err.message, "error");
    }
  });

  signupForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const form = new FormData(signupForm);
    try {
      await api("/account/create", {
        method: "POST",
        token: "",
        body: {
          userName: form.get("userName"),
          email: form.get("email"),
          phone: form.get("phone"),
          password: form.get("password"),
          accountType: form.get("accountType"),
        },
      });
      toast("Account opened! Logging you in…");
      const loginData = await api("/account/login", {
        method: "POST",
        token: "",
        body: { userName: form.get("userName"), password: form.get("password") },
      });
      localStorage.setItem(TOKEN_KEY, loginData.token);
      await enterApp();
    } catch (err) {
      toast(err.message, "error");
    }
  });

  // ---------------- Navigation ----------------
  const navTabs = document.getElementById("nav-tabs");
  navTabs.addEventListener("click", (e) => {
    const btn = e.target.closest(".nav-btn");
    if (!btn) return;
    showView(btn.dataset.view);
  });

  document.querySelectorAll("[data-view-jump]").forEach((el) => {
    el.addEventListener("click", () => {
      showView(el.dataset.viewJump);
      if (el.dataset.tabJump) selectTransactTab(el.dataset.tabJump);
    });
  });

  function showView(view) {
    document.querySelectorAll(".nav-btn").forEach((b) => b.classList.toggle("active", b.dataset.view === view));
    document.querySelectorAll(".view").forEach((v) => v.classList.toggle("active", v.id === "view-" + view));
    if (view === "statements") loadStatement();
    if (view === "security") loadFraud();
    if (view === "admin") loadAdminIfUnlocked();
  }

  document.getElementById("logout-btn").addEventListener("click", async () => {
    try { await api("/account/logout", { method: "POST" }); } catch (e) { /* ignore */ }
    localStorage.removeItem(TOKEN_KEY);
    sessionStorage.removeItem(ADMIN_TOKEN_KEY);
    appShell.classList.add("hidden");
    authScreen.classList.remove("hidden");
  });

  document.querySelectorAll('[data-refresh="statements"]').forEach((b) => b.addEventListener("click", loadStatement));
  document.querySelectorAll('[data-refresh="security"]').forEach((b) => b.addEventListener("click", loadFraud));

  // ---------------- Dashboard ----------------
  async function loadDashboard() {
    const [balanceData, infoData] = await Promise.all([
      api("/account/balance"),
      api("/account/info"),
    ]);
    currentInfo = infoData;

    document.getElementById("balance-amount").textContent = money(balanceData.balance);
    document.getElementById("balance-asof").textContent = new Date().toLocaleString("en-IN");
    document.getElementById("account-id-masked").textContent = maskAccountNumber(infoData.accountID);
    document.getElementById("account-type").textContent = capitalize(infoData.accountType) + " Account";
    document.getElementById("account-status").textContent = infoData.isActive ? "Active" : "Inactive";
    document.getElementById("account-status").classList.toggle("status-good", infoData.isActive);

    document.getElementById("info-username").textContent = infoData.userName;
    document.getElementById("session-user").textContent = infoData.userName + " · " + maskAccountNumber(infoData.accountID);
    document.getElementById("greeting-text").textContent = `${greetingForNow()}, ${infoData.userName}`;
    document.getElementById("topbar-date").textContent = new Date().toLocaleDateString("en-IN", {
      weekday: "long", day: "2-digit", month: "long", year: "numeric",
    });

    try {
      const history = await api("/transaction/history");
      lastStatement = history.transactions;
      renderRecentActivity(document.getElementById("recent-activity"), [...history.transactions].slice(-5).reverse());
    } catch (e) { /* no transactions yet */ }
  }

  function renderRecentActivity(container, transactions) {
    if (!transactions || transactions.length === 0) {
      container.innerHTML = '<p class="muted empty-state">No transactions yet.</p>';
      return;
    }
    const incomingTypes = new Set(["DEPOSIT", "TRANSFER_RECEIVED"]);
    container.innerHTML = transactions
      .map((txn) => {
        const isIn = incomingTypes.has(txn.type);
        const sign = isIn ? "+" : "-";
        const dir = isIn ? "in" : "out";
        return `
          <div class="txn-item">
            <div class="txn-left">
              <div class="txn-icon ${dir}">${isIn ? "↓" : "↑"}</div>
              <div class="txn-meta">
                <span class="txn-type">${prettyType(txn.type)}</span>
                <span class="txn-time">${escapeHtml(txn.description || "")} · ${formatDateIndian(txn.timestamp)}</span>
              </div>
            </div>
            <span class="txn-amount ${dir}">${sign}${money(txn.amount)}</span>
          </div>`;
      })
      .join("");
  }

  function prettyType(type) {
    return { DEPOSIT: "Deposit", WITHDRAWAL: "Withdrawal", TRANSFER: "Fund Transfer", TRANSFER_RECEIVED: "Money Received" }[type] || type;
  }

  // ---------------- Statements ----------------
  async function loadStatement() {
    const tbody = document.getElementById("statement-body");
    try {
      const data = await api("/transaction/history");
      lastStatement = data.transactions;
      const rows = [...data.transactions].reverse();
      if (rows.length === 0) {
        tbody.innerHTML = '<tr><td colspan="6" class="muted empty-state">No transactions yet.</td></tr>';
        return;
      }
      const incomingTypes = new Set(["DEPOSIT", "TRANSFER_RECEIVED"]);
      tbody.innerHTML = rows
        .map((txn) => {
          const isIn = incomingTypes.has(txn.type);
          return `
            <tr>
              <td>${formatDateIndian(txn.timestamp)}</td>
              <td class="mono">${escapeHtml(txn.transactionID)}</td>
              <td class="statement-desc">${prettyType(txn.type)}${txn.description ? " — " + escapeHtml(txn.description) : ""}</td>
              <td class="num">${isIn ? "" : `<span class="amount-debit">${money(txn.amount)}</span>`}</td>
              <td class="num">${isIn ? `<span class="amount-credit">${money(txn.amount)}</span>` : ""}</td>
              <td class="num mono">${money(txn.balanceAfter)}</td>
            </tr>`;
        })
        .join("");
    } catch (err) {
      tbody.innerHTML = `<tr><td colspan="6" class="muted empty-state">${escapeHtml(err.message)}</td></tr>`;
    }
  }

  document.getElementById("btn-print-statement").addEventListener("click", () => window.print());

  document.getElementById("btn-download-statement").addEventListener("click", () => {
    if (!lastStatement.length) {
      toast("No transactions to export yet.", "error");
      return;
    }
    const header = "Date,Transaction ID,Type,Description,Amount,Balance After\n";
    const rows = lastStatement
      .map((t) => [formatDateIndian(t.timestamp), t.transactionID, t.type, `"${(t.description || "").replace(/"/g, '""')}"`, t.amount, t.balanceAfter].join(","))
      .join("\n");
    const blob = new Blob([header + rows], { type: "text/csv;charset=utf-8;" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = `fincore_statement_${(currentInfo && currentInfo.accountID) || "account"}.csv`;
    a.click();
    URL.revokeObjectURL(url);
  });

  // ---------------- Fraud / Security ----------------
  async function loadFraud() {
    const container = document.getElementById("fraud-list");
    try {
      const data = await api("/fraud/alerts");
      if (!data.alerts || data.alerts.length === 0) {
        container.innerHTML = '<p class="muted empty-state">No fraud alerts on this account. Stay safe.</p>';
        return;
      }
      container.innerHTML = data.alerts
        .map(
          (a) => `
          <div class="txn-item">
            <div class="txn-meta">
              <span class="txn-type">${escapeHtml(a.reason)}</span>
              <span class="txn-time">${formatDateIndian(a.timestamp)}</span>
            </div>
            <span class="risk-badge risk-${a.riskLevel}">${a.riskLevel}</span>
          </div>`
        )
        .join("");
    } catch (err) {
      container.innerHTML = `<p class="muted empty-state">${escapeHtml(err.message)}</p>`;
    }
  }

  // ---------------- Admin ----------------
  document.getElementById("admin-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const tokenInput = document.getElementById("admin-token");
    sessionStorage.setItem(ADMIN_TOKEN_KEY, tokenInput.value);
    await loadAdminIfUnlocked();
  });

  async function loadAdminIfUnlocked() {
    const adminToken = sessionStorage.getItem(ADMIN_TOKEN_KEY);
    if (!adminToken) return;
    try {
      const stats = await api("/admin/stats", { token: adminToken });
      document.getElementById("admin-stats").classList.remove("hidden");
      document.getElementById("admin-total-accounts").textContent = stats.totalAccounts;
      document.getElementById("admin-total-balance").textContent = money(stats.totalBalance);
      document.getElementById("admin-total-txns").textContent = stats.totalTransactions;
      document.getElementById("admin-active-sessions").textContent = stats.activeSessions;
    } catch (err) {
      toast(err.message, "error");
      sessionStorage.removeItem(ADMIN_TOKEN_KEY);
      document.getElementById("admin-stats").classList.add("hidden");
    }
  }

  // ---------------- Fund Transfer tabs ----------------
  function selectTransactTab(tab) {
    document.querySelectorAll("#transact-tabs .tab-btn").forEach((b) => b.classList.toggle("active", b.dataset.transactTab === tab));
    document.querySelectorAll(".txn-form").forEach((f) => f.classList.toggle("hidden", f.dataset.action !== tab));
  }

  document.getElementById("transact-tabs").addEventListener("click", (e) => {
    const btn = e.target.closest(".tab-btn");
    if (!btn) return;
    selectTransactTab(btn.dataset.transactTab);
  });

  document.querySelectorAll(".txn-form").forEach((form) => {
    form.addEventListener("submit", async (e) => {
      e.preventDefault();
      const action = form.dataset.action;
      const fd = new FormData(form);
      const body = {};
      fd.forEach((value, key) => (body[key] = key === "amount" ? Number(value) : value));

      try {
        const data = await api("/transaction/" + action, { method: "POST", body });
        toast(data.message + " — " + money(body.amount), "success");
        form.reset();
        await loadDashboard();
        const activeView = document.querySelector(".view.active").id;
        if (activeView === "view-statements") loadStatement();
      } catch (err) {
        toast(err.message, "error");
      }
    });
  });

  // ---------------- Boot ----------------
  async function enterApp() {
    authScreen.classList.add("hidden");
    appShell.classList.remove("hidden");
    showView("dashboard");
    await loadDashboard();
  }

  async function boot() {
    const token = localStorage.getItem(TOKEN_KEY);
    if (!token) return;
    try {
      await enterApp();
    } catch (err) {
      localStorage.removeItem(TOKEN_KEY);
      authScreen.classList.remove("hidden");
      appShell.classList.add("hidden");
    }
  }

  boot();
})();
