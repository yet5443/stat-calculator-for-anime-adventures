const translations = {
  ru: {
    nav_features: "Возможности",
    nav_how: "Как работает",
    eyebrow: "Утилита для Anime Adventures",
    hero_title: 'Проверь прокачку юнитов <span>за секунду</span>',
    hero_text: "StatCalc получает базовые статы с вики и сравнивает Damage, Range и SPA с реальными значениями.",
    download: "Скачать для Windows",
    source: "Исходный код",
    windows_note: "Windows · 64-bit · без установки",
    demo_damage: "Урон",
    demo_clean: "Чистый урон",
    metric_stats: "типов статов",
    metric_languages: "языка интерфейса",
    metric_setup: "зависимостей",
    features_label: "Возможности",
    features_title: "Всё для точного расчёта",
    feature1_title: "Поиск юнитов",
    feature1_text: "Введите имя или ссылку на вики. StatCalc найдёт подходящую страницу и проверит совпадение названия.",
    feature2_title: "Ранг ролла",
    feature2_text: "Считает разницу в процентах и определяет ранги от C до SSS с учётом проклятий.",
    feature3_title: "Анти-скам",
    feature3_text: "Предупреждает о подозрительных значениях, неправильно указанной форме и несходящихся проклятиях.",
    how_label: "Как работает",
    how_title: "Три шага до результата",
    step1_title: "Введите юнит",
    step1_text: "Название или ссылка на страницу вики.",
    step2_title: "Укажите статы",
    step2_text: "Damage, Range, SPA или данные из скриншота.",
    step3_title: "Получите ранг",
    step3_text: "Программа рассчитает чистое значение и предупреждения.",
    footer: "Неофициальный инструмент для Anime Adventures."
  },
  en: {
    nav_features: "Features",
    nav_how: "How it works",
    eyebrow: "Anime Adventures utility",
    hero_title: 'Check unit stats <span>in seconds</span>',
    hero_text: "StatCalc reads base stats from the wiki and compares Damage, Range and SPA against your values.",
    download: "Download for Windows",
    source: "Source code",
    windows_note: "Windows · 64-bit · no installation",
    demo_damage: "Damage",
    demo_clean: "Clean damage",
    metric_stats: "stat types",
    metric_languages: "interface languages",
    metric_setup: "dependencies",
    features_label: "Features",
    features_title: "Everything for an exact check",
    feature1_title: "Unit search",
    feature1_text: "Enter a name or a wiki link. StatCalc finds the matching page and validates the title.",
    feature2_title: "Roll rank",
    feature2_text: "Calculates percentage differences and determines ranks from C to SSS with curse adjustments.",
    feature3_title: "Anti-scam",
    feature3_text: "Flags suspicious values, incorrect unit forms and curse values that do not add up.",
    how_label: "How it works",
    how_title: "Three steps to a result",
    step1_title: "Enter a unit",
    step1_text: "A unit name or its wiki page URL.",
    step2_title: "Enter stats",
    step2_text: "Damage, Range, SPA or values from a screenshot.",
    step3_title: "Get the rank",
    step3_text: "The app calculates clean values and warnings.",
    footer: "Unofficial utility for Anime Adventures."
  }
};

const saved = localStorage.getItem("statcalc-lang");
let language = saved === "en" ? "en" : "ru";

function applyLanguage(next) {
  language = next;
  document.documentElement.lang = next;
  document.getElementById("langLabel").textContent = next === "ru" ? "EN" : "RU";
  localStorage.setItem("statcalc-lang", next);
  document.querySelectorAll("[data-i18n]").forEach((element) => {
    const key = element.dataset.i18n;
    if (translations[next][key]) element.innerHTML = translations[next][key];
  });
  document.title = next === "ru"
    ? "StatCalc — Anime Adventures"
    : "StatCalc — Anime Adventures";
}

document.getElementById("langToggle").addEventListener("click", () => {
  applyLanguage(language === "ru" ? "en" : "ru");
});

applyLanguage(language);
