const translations = {
  ru: {
    nav_features: "Возможности",
    nav_how: "Как работает",
    eyebrow: "Калькулятор для Anime Adventures",
    hero_title: 'Проверь прокачку юнитов <span>за считанные секунды</span>',
    hero_text: "Программа берёт базовые параметры юнитов с вики Anime Adventures и сравнивает их с показателями из игры.",
    download: "Скачать для Windows",
    source: "Исходный код",
    windows_note: "Windows · 64-bit · без установки",
    demo_damage: "Урон",
    demo_query_label: "Поиск юнита",
    demo_source: "animeadventures.fandom.com",
    demo_clean: "Урон без проклятия",
    metric_stats: "параметра для проверки",
    metric_languages: "языка интерфейса",
    metric_setup: "внешних зависимостей",
    ribbon_curse: "проклятие",
    features_label: "Возможности",
    features_title: "Всё для точного расчёта",
    feature1_title: "Поиск юнитов",
    feature1_text: "Введите название юнита или ссылку на его страницу. Программа найдёт нужную эволюцию и проверит совпадение названия.",
    feature2_title: "Ранг ролла",
    feature2_text: "Рассчитывает отклонение Damage, Range и SPA в процентах и определяет ранг от C до SSS с учётом проклятия.",
    feature3_title: "Анти-скам",
    feature3_text: "Поможет заметить значение выше лимита SSS, неверную эволюцию, эффект трейтов и несогласованные данные о проклятии.",
    how_label: "Как работает",
    how_title: "Три шага до результата",
    step1_title: "Введите юнит",
    step1_text: "Название юнита или ссылка на страницу вики.",
    step2_title: "Укажите статы",
    step2_text: "Укажите Damage, Range, SPA или значения со скриншота.",
    step3_title: "Получите ранг",
    step3_text: "Получите чистое значение, ранг и возможные предупреждения.",
    footer: "Неофициальный инструмент для Anime Adventures."
  },
  en: {
    nav_features: "Features",
    nav_how: "How it works",
    eyebrow: "Anime Adventures utility",
    hero_title: 'Check unit stats <span>in seconds</span>',
    hero_text: "StatCalc reads Level 1 base values from the Anime Adventures wiki and compares them with stats from your unit.",
    download: "Download for Windows",
    source: "Source code",
    windows_note: "Windows · 64-bit · no installation",
    demo_damage: "Damage",
    demo_query_label: "Unit search",
    demo_source: "animeadventures.fandom.com",
    demo_clean: "Damage without curse",
    metric_stats: "stats to verify",
    metric_languages: "interface languages",
    metric_setup: "dependencies",
    ribbon_curse: "curse",
    features_label: "Features",
    features_title: "Everything for an exact check",
    feature1_title: "Unit search",
    feature1_text: "Enter a unit name or wiki link. StatCalc finds the matching evolution and validates the page title.",
    feature2_title: "Roll rank",
    feature2_text: "Calculates Damage, Range and SPA differences in percent and determines a rank from C to SSS.",
    feature3_title: "Anti-scam",
    feature3_text: "Flags values above the SSS limit, incorrect evolutions, trait effects and inconsistent curse data.",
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
const browserLanguage = navigator.language || navigator.userLanguage || "ru";
let language = saved === "ru" || saved === "en"
  ? saved
  : (browserLanguage.toLowerCase().startsWith("ru") ? "ru" : "en");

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
