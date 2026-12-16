const translations = {
  ru: {
    nav_aria: "Навигация по странице",
    terminal_aria: "Пример вывода консольной утилиты StatCalc",
    features_aria: "Возможности StatCalc",
    nav_features: "Возможности",
    nav_faq: "Вопросы",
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
    terminal_example: "Пример вывода",
    feature_search: "Найди базовые статы",
    feature_search_text: "По имени юнита или ссылке на Anime Adventures Wiki.",
    wiki_source: "ВИКИ · УРОВЕНЬ 1",
    feature_calc: "Рассчитай процент",
    feature_calc_text: "Сравни базовое и заявленное значение, учитывая проклятие.",
    compare_base: "БАЗА",
    compare_claimed: "ЗАЯВЛЕНО",
    compare_actual: "ФАКТИЧЕСКИ",
    feature_warn: "Проверь заявление",
    feature_warn_text: "Калькулятор покажет процент и предупредит, если значения выглядят подозрительно.",
    faq_aria: "Часто задаваемые вопросы",
    faq_eyebrow: "Коротко о главном",
    faq_title: "Частые вопросы",
    faq_description: "Как устроен StatCalc и что нужно для проверки.",
    faq_q1: "Как проверить статы юнита?",
    faq_a1: "Скачайте StatCalc для Windows, введите имя юнита или ссылку на его страницу в вики, затем укажите значения из игры и проклятие. Калькулятор сравнит их с базой 1-го уровня.",
    faq_q2: "Откуда берутся базовые статы?",
    faq_a2: "StatCalc загружает данные со страниц Anime Adventures Wiki при поиске. Для этого нужен доступ к интернету; если страница или стат не найдены, проверьте название юнита и попробуйте ссылку на страницу.",
    faq_q3: "Это официальный инструмент игры?",
    faq_a3: "Нет. Это независимая утилита сообщества для проверки заявленных характеристик перед обменом; она не связана с разработчиками Anime Adventures.",
    faq_q4: "Почему результат может отличаться?",
    faq_a4: "Проверьте выбранную форму юнита, базовые данные вики, введённые значения и знак проклятия. Баффы, трейты и уровень могут влиять на характеристики в игре.",
    footer: "Неофициальная утилита для Anime Adventures"
  },
  en: {
    nav_aria: "Page navigation",
    terminal_aria: "StatCalc console output example",
    features_aria: "StatCalc features",
    nav_features: "Features",
    nav_faq: "FAQ",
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
    terminal_example: "Output example",
    feature_search: "Look up base stats",
    feature_search_text: "Search by unit name or Anime Adventures Wiki link.",
    wiki_source: "WIKI · LEVEL 1",
    feature_calc: "Calculate the percentage",
    feature_calc_text: "Compare base and claimed values, with curse adjustments.",
    compare_base: "BASE",
    compare_claimed: "CLAIMED",
    compare_actual: "ACTUAL",
    feature_warn: "Verify the claim",
    feature_warn_text: "See the percentage and get a warning when values look suspicious.",
    faq_aria: "Frequently asked questions",
    faq_eyebrow: "The essentials",
    faq_title: "Frequently asked questions",
    faq_description: "How StatCalc works and what you need to check a claim.",
    faq_q1: "How do I check a unit's stats?",
    faq_a1: "Download StatCalc for Windows, enter a unit name or its wiki page link, then enter the in-game values and curse. The calculator compares them with the Level 1 base stats.",
    faq_q2: "Where do the base stats come from?",
    faq_a2: "StatCalc fetches data from Anime Adventures Wiki pages when you search. An internet connection is required; if a page or stat is missing, check the unit name or try its page link.",
    faq_q3: "Is this an official game tool?",
    faq_a3: "No. This is an independent community utility for checking claimed stats before a trade; it is not affiliated with the Anime Adventures developers.",
    faq_q4: "Why might the result be different?",
    faq_a4: "Check the selected unit form, wiki base stats, entered values, and curse sign. In-game buffs, traits, and level can affect a unit's stats.",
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
      "https://api.github.com/repos/yet5443/stat-calculator-for-anime-adventures/releases/latest",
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
