const translations = {
  ru: {
    eyebrow: "Проверка статов перед сделкой",
    title: 'Проверь заявленные статы.<br /><em>Сверь проценты.</em>',
    description: "Введи базовый и текущий урон — калькулятор посчитает фактический процент прокачки и поможет проверить слова продавца.",
    download: "Скачать для Windows",
    source: "Исходный код",
    hint: "Windows · запуск без установки",
    preview_label: "ПРИМЕР",
    unit_label: "ЮНИТ",
    unit_name: "Название юнита",
    result_label: "ФАКТИЧЕСКИЙ ПРОЦЕНТ",
    preview_note: "Базовый урон → фактический процент → сверка статов",
    feature_search: "Базовый урон",
    feature_search_text: "Найди юнита по имени или ссылке на вики.",
    feature_calc: "Фактический процент",
    feature_calc_text: "Сравни базовый урон с текущим, учитывая проклятие.",
    feature_warn: "Антискам-проверка",
    feature_warn_text: "Сверь заявленные статы и получи предупреждение, если цифры не сходятся.",
    footer: "Неофициальный фанатский инструмент"
  },
  en: {
    eyebrow: "Check stats before you trade",
    title: 'Verify the claimed stats.<br /><em>Check the percentage.</em>',
    description: "Enter the base and current damage to calculate the actual stat percentage and check whether a seller's claim adds up.",
    download: "Download for Windows",
    source: "Source code",
    hint: "Windows · runs without installation",
    preview_label: "PREVIEW",
    unit_label: "UNIT",
    unit_name: "Unit name",
    result_label: "ACTUAL PERCENTAGE",
    preview_note: "Base damage → actual percentage → stat check",
    feature_search: "Look up base damage",
    feature_search_text: "Find a unit by name or wiki link.",
    feature_calc: "Calculate the stat percentage",
    feature_calc_text: "Compare base and current damage, including curse.",
    feature_warn: "Anti-scam check",
    feature_warn_text: "Verify the claimed stats and flag values that do not add up.",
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
