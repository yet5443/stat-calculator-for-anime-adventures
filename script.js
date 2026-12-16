const translations = {
  ru: {
    eyebrow: "Инструмент для Anime Adventures",
    title: 'Проверь статы.<br /><em>Узнай свой ролл.</em>',
    description: "StatCalc сверяет характеристики юнита с базовыми значениями из вики и помогает оценить результат прокачки.",
    download: "Скачать для Windows",
    source: "Исходный код",
    hint: "Windows · запуск без установки",
    preview_label: "ПРИМЕР",
    unit_label: "ЮНИТ",
    unit_name: "Название юнита",
    result_label: "РАНГ ПРОКАЧКИ",
    preview_note: "Поиск юнита, проверка статов и расчёт результата",
    feature_search: "Поиск юнита",
    feature_search_text: "По названию или ссылке на вики.",
    feature_calc: "Расчёт прокачки",
    feature_calc_text: "Damage, Range, SPA и влияние проклятия.",
    feature_warn: "Проверка результата",
    feature_warn_text: "Ранг ролла и предупреждения о подозрительных значениях.",
    footer: "Неофициальный фанатский инструмент"
  },
  en: {
    eyebrow: "A tool for Anime Adventures",
    title: 'Check your stats.<br /><em>Know your roll.</em>',
    description: "StatCalc compares a unit's stats with base values from the wiki to help you evaluate its roll.",
    download: "Download for Windows",
    source: "Source code",
    hint: "Windows · runs without installation",
    preview_label: "PREVIEW",
    unit_label: "UNIT",
    unit_name: "Unit name",
    result_label: "ROLL RANK",
    preview_note: "Find a unit, check its stats and calculate the result",
    feature_search: "Find a unit",
    feature_search_text: "Search by name or wiki link.",
    feature_calc: "Calculate the roll",
    feature_calc_text: "Damage, Range, SPA and curse adjustments.",
    feature_warn: "Check the result",
    feature_warn_text: "Roll rank and warnings for suspicious values.",
    footer: "Unofficial fan-made tool"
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
