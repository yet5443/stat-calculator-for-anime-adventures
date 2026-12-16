const translations = {
  ru: {
    nav_aria: "Навигация по странице",
    terminal_aria: "Пример вывода консольной утилиты StatCalc",
    features_aria: "Возможности StatCalc",
    nav_features: "Возможности",
    nav_download: "Скачать",
    eyebrow: "Перед сделкой · сверь характеристики",
    title: 'Не верь на слово.<br /><em>Сверь проценты.</em>',
    description: "StatCalc сверяет заявленные характеристики с базовыми статами юнита и рассчитывает фактический процент прокачки.",
    download: "Скачать для Windows",
    download_count_label: "Скачиваний:",
    download_count_unavailable: "недоступно",
    source: "Исходный код",
    hint: "Windows · запуск без установки",
    terminal_title: "Roblox Anime Adventures — проверка статов юнита (WinHTTP)",
    terminal_prompt: "Введите имя юнита или ссылку на вики",
    terminal_hint: "(q — выход, lang — English)",
    terminal_input: "название юнита",
    terminal_base: "Базовые статы (Lvl 1)",
    terminal_check: "Что проверяем",
    terminal_all: "Enter — всё",
    terminal_stat_prompt: "Урон (база —)",
    terminal_stat_hint: "значение или % [Enter — пропустить]:",
    terminal_curse_prompt: "Проклятие на Damage в %",
    terminal_curse_hint: "(-5.5 если режет, 8 если даёт) [Enter = 0, q — выход]:",
    terminal_result: "Результат",
    table_stat: "Стат",
    table_base: "База",
    table_input: "В игре",
    table_clean: "Чистый",
    table_rank: "Ранг",
    terminal_again: "Enter — новый расчёт, q — выход",
    feature_search: "Найди базовые статы",
    feature_search_text: "По имени юнита или ссылке на Anime Adventures Wiki.",
    wiki_source: "ВИКИ · УРОВЕНЬ 1",
    lookup_placeholder: "Название юнита или ссылка",
    feature_calc: "Рассчитай процент",
    feature_calc_text: "Сравни базовое и заявленное значение, учитывая проклятие.",
    compare_base: "БАЗА",
    compare_claimed: "ЗАЯВЛЕНО",
    compare_actual: "ФАКТИЧЕСКИ",
    feature_warn: "Проверь заявление",
    feature_warn_text: "Калькулятор покажет процент и предупредит, если значения выглядят подозрительно.",
    verify_label: "ОЖИДАЕТ ВВОДА",
    footer: "Неофициальная утилита для Anime Adventures"
  },
  en: {
    nav_aria: "Page navigation",
    terminal_aria: "StatCalc console output example",
    features_aria: "StatCalc features",
    nav_features: "Features",
    nav_download: "Download",
    eyebrow: "Before you trade · verify the stats",
    title: 'Don’t take their word.<br /><em>Check the stats.</em>',
    description: "StatCalc compares claimed stats with a unit’s base values and calculates the actual percentage difference.",
    download: "Download for Windows",
    download_count_label: "Downloads:",
    download_count_unavailable: "unavailable",
    source: "Source code",
    hint: "Windows · runs without installation",
    terminal_title: "Roblox Anime Adventures — unit stat checker (WinHTTP)",
    terminal_prompt: "Enter a unit name or wiki link",
    terminal_hint: "(q - quit, lang - Русский)",
    terminal_input: "unit name",
    terminal_base: "Base stats (Lvl 1)",
    terminal_check: "What to check",
    terminal_all: "Enter = all",
    terminal_stat_prompt: "Damage (base —)",
    terminal_stat_hint: "value or % [Enter to skip]:",
    terminal_curse_prompt: "Curse on Damage in %",
    terminal_curse_hint: "(-5.5 if it reduces, 8 if it boosts) [Enter = 0, q - quit]:",
    terminal_result: "Result",
    table_stat: "Stat",
    table_base: "Base",
    table_input: "Input",
    table_clean: "Clean",
    table_rank: "Rank",
    terminal_again: "Enter — new calculation, q — quit",
    feature_search: "Look up base stats",
    feature_search_text: "Search by unit name or Anime Adventures Wiki link.",
    wiki_source: "WIKI · LEVEL 1",
    lookup_placeholder: "Unit name or wiki link",
    feature_calc: "Calculate the percentage",
    feature_calc_text: "Compare base and claimed values, with curse adjustments.",
    compare_base: "BASE",
    compare_claimed: "CLAIMED",
    compare_actual: "ACTUAL",
    feature_warn: "Verify the claim",
    feature_warn_text: "See the percentage and get a warning when values look suspicious.",
    verify_label: "WAITING FOR INPUT",
    footer: "Unofficial Anime Adventures utility"
  }
};

const languageButton = document.getElementById("langToggle");
const browserLanguage = navigator.language || "en";
let language;

try {
  const savedLanguage = localStorage.getItem("statcalc-language");
  language = savedLanguage === "ru" || savedLanguage === "en"
    ? savedLanguage
    : (browserLanguage.toLowerCase().startsWith("ru") ? "ru" : "en");
} catch {
  language = browserLanguage.toLowerCase().startsWith("ru") ? "ru" : "en";
}

function setLanguage(nextLanguage) {
  language = nextLanguage;
  document.documentElement.lang = language;
  languageButton.textContent = language === "ru" ? "EN" : "RU";
  languageButton.setAttribute("aria-label", language === "ru" ? "Switch to English" : "Переключить на русский");

  document.querySelectorAll("[data-i18n]").forEach((element) => {
    element.innerHTML = translations[language][element.dataset.i18n];
  });
  document.querySelectorAll("[data-i18n-aria]").forEach((element) => {
    element.setAttribute("aria-label", translations[language][element.dataset.i18nAria]);
  });

  const bannerTitle = document.getElementById("consoleTitle").textContent;
  const bannerWidth = Math.max(50, Array.from(bannerTitle).length + 4);
  const bannerLine = "─".repeat(bannerWidth);
  document.getElementById("consoleTopBorder").textContent = `╭${bannerLine}╮`;
  document.getElementById("consoleMiddle").textContent =
    `│  ${bannerTitle}${" ".repeat(bannerWidth - Array.from(bannerTitle).length - 2)}│`;
  document.getElementById("consoleBottomBorder").textContent = `╰${bannerLine}╯`;

  try {
    localStorage.setItem("statcalc-language", language);
  } catch {
    // Language selection still works for the current page view.
  }
}

languageButton.addEventListener("click", () => {
  setLanguage(language === "ru" ? "en" : "ru");
});

setLanguage(language);

async function loadDownloadCount() {
  const countElement = document.getElementById("downloadCount");

  try {
    const response = await fetch(
      "https://api.github.com/repos/yet5443/stat-calculator-for-anime-adventures/releases/tags/release",
      { headers: { Accept: "application/vnd.github+json" } }
    );
    if (!response.ok) {
      throw new Error(`GitHub API returned ${response.status}`);
    }

    const release = await response.json();
    const asset = release.assets.find((item) => item.name === "statcalc.exe");
    if (!asset || !Number.isInteger(asset.download_count)) {
      throw new Error("Release download asset is unavailable");
    }

    countElement.textContent = asset.download_count.toLocaleString(language);
  } catch (error) {
    console.error("Could not load StatCalc download count:", error);
    countElement.textContent = translations[language].download_count_unavailable;
  }
}

loadDownloadCount();
