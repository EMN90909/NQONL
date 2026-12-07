export function validateNqonl(line: string): boolean {
  const parts = line.trim().split(/ +/);
  return parts.length > 0 && parts.every(p => { const i = p.indexOf('='); return i > 0 && i < p.length - 1; });
}
if (!validateNqonl('name=demo version=1.0 private=true')) throw new Error('fail');
console.log('TS_NQONL_OK');
