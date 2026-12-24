// Kit configurator. Proposed prices from business/unit-economics.md and business/crowd-supply.md.
// No data leaves the page: there is no form submission and nothing is stored.
const PRICES = { full: 1999, electronics: 899, base: 449, baseBundle: 400, install: 299 };
const NAMES = { full: "Full kit", electronics: "Electronics kit" };
const $ = (id) => document.getElementById(id);
const usd = (n) => `$${n.toLocaleString("en-US")}`;

function state() {
  return {
    mower: $("mower").value,
    kit: document.querySelector('input[name="kit"]:checked').value,
    base: $("base").checked,
    install: $("install").checked,
  };
}

function render() {
  const s = state();
  // Install is offered only for a full kit on a supported mower.
  const installOk = s.kit === "full" && s.mower === "d170";
  $("install").disabled = !installOk;
  if (!installOk) $("install").checked = false;
  const bundle = s.kit === "full";
  $("base-price").textContent = usd(bundle ? PRICES.baseBundle : PRICES.base);
  $("base-bundle").hidden = !bundle;
  $("mower-hint").hidden = s.mower === "d170";

  const lines = [];
  if (s.kit !== "none") lines.push([NAMES[s.kit], PRICES[s.kit]]);
  if (s.base) lines.push(["RTK base station", bundle ? PRICES.baseBundle : PRICES.base]);
  if ($("install").checked) lines.push(["Installation", PRICES.install]);
  const list = $("lines");
  list.replaceChildren(...lines.map(([name, p]) => {
    const li = document.createElement("li");
    const n = document.createElement("span"); n.textContent = name;
    const v = document.createElement("span"); v.className = "num"; v.textContent = usd(p);
    li.append(n, v);
    return li;
  }));
  if (!lines.length) {
    const li = document.createElement("li"); li.textContent = "Nothing selected"; list.append(li);
  }
  $("total").textContent = usd(lines.reduce((a, [, p]) => a + p, 0));

  let warn = "";
  if (s.kit !== "none" && s.mower === "other") warn = "Your model is not supported yet. A kit ships only after its vehicle profile and brackets are checked.";
  else if (s.kit !== "none" && !s.base) warn = "Without the base station the kit needs RTK corrections from another source.";
  $("warn").textContent = warn;
  $("warn").hidden = !warn;
  $("copied").textContent = "";
  return lines;
}

document.getElementById("kit-form").addEventListener("change", render);
document.getElementById("kit-form").addEventListener("submit", (e) => e.preventDefault());
$("copy").addEventListener("click", async () => {
  const lines = render();
  const text = [`Furrow kit configuration (proposed prices)`, `Mower: ${$("mower").selectedOptions[0].textContent}`,
    ...lines.map(([n, p]) => `${n}: ${usd(p)}`), `Total: ${$("total").textContent}`].join("\n");
  try { await navigator.clipboard.writeText(text); $("copied").textContent = "Copied."; }
  catch { $("copied").textContent = "Copy is blocked in this browser; select the summary instead."; }
});
render();

// Theme: follows the device until the visitor picks one (same as the home page).
const themeBtn = $("theme");
const order = ["system", "light", "dark"];
let theme = document.documentElement.dataset.theme || "system";
themeBtn.textContent = `Theme: ${theme}`;
themeBtn.onclick = () => {
  theme = order[(order.indexOf(theme) + 1) % order.length];
  if (theme === "system") { delete document.documentElement.dataset.theme; try { localStorage.removeItem("furrow-theme"); } catch {} }
  else { document.documentElement.dataset.theme = theme; try { localStorage.setItem("furrow-theme", theme); } catch {} }
  themeBtn.textContent = `Theme: ${theme}`;
};
