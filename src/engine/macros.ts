function pad(value: number): string {
  return String(value).padStart(2, '0');
}

function rocYear(date: Date): number {
  return date.getFullYear() - 1911;
}

function weekday(date: Date): string {
  return ['日', '一', '二', '三', '四', '五', '六'][date.getDay()] ?? '';
}

export function expandMacro(name: string, now = new Date()): string {
  const year = now.getFullYear();
  const month = now.getMonth() + 1;
  const day = now.getDate();
  switch (name) {
    case 'MACRO@DATE_TODAY_SHORT':
    case 'MACRO@DATE_TODAY_MEDIUM':
      return `${year}/${pad(month)}/${pad(day)}`;
    case 'MACRO@DATE_TODAY_MEDIUM_ROC':
      return `${rocYear(now)}/${pad(month)}/${pad(day)}`;
    case 'MACRO@DATE_TODAY_MEDIUM_CHINESE':
      return `${year}年${month}月${day}日`;
    case 'MACRO@DATE_TODAY_WEEKDAY':
    case 'MACRO@DATE_TODAY_WEEKDAY_SHORT':
      return `星期${weekday(now)}`;
    case 'MACRO@DATE_TOMORROW_SHORT':
    case 'MACRO@DATE_TOMORROW_MEDIUM': {
      const next = new Date(now);
      next.setDate(day + 1);
      return `${next.getFullYear()}/${pad(next.getMonth() + 1)}/${pad(next.getDate())}`;
    }
    case 'MACRO@TIME_NOW_SHORT':
    case 'MACRO@TIME_NOW_MEDIUM':
      return `${pad(now.getHours())}:${pad(now.getMinutes())}`;
    default:
      return name.startsWith('MACRO@') ? '' : name;
  }
}
