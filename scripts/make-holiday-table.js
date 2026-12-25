// Writes calc/holiday_table.blood: days of the Chinese and Islamic calendars, which follow the moon.
// Usage: node make-holiday-table.js calc/holiday_table.blood
const day=(y,m,d)=>Math.floor(Date.UTC(y,m-1,d)/864e5);
const u=new Intl.DateTimeFormat("en-u-ca-islamic-umalqura",{timeZone:"UTC",year:"numeric",month:"numeric",day:"numeric"});
const parts=(f,n)=>Object.fromEntries(f.formatToParts(new Date(n*864e5)).map(p=>[p.type,p.value]));
const start={},eid={},adha={};
for(let n=day(1899,1,1);n<day(2174,1,1);n++){const p=parts(u,n);const y=+p.year;
 if(p.month=="9"&&p.day=="1")start[y]=n;if(p.month=="10"&&p.day=="1")eid[y]=n;if(p.month=="12"&&p.day=="10")adha[y]=n;}
const ys=Object.keys(start).map(Number).filter(y=>eid[y]&&adha[y]);
const c=new Intl.DateTimeFormat("en-u-ca-chinese",{timeZone:"UTC",month:"numeric",day:"numeric"});
// Three new moons fall within minutes of midnight in Beijing, and ICU puts them on the wrong day.
const right={1954:33,2027:36,2030:33};
const cny=[];for(let y=1900;y<=2100;y++){if(right[y]){cny.push(right[y]);continue}for(let n=day(y,1,19);n<day(y,2,24);n++){const p=parts(c,n);if(p.month=="1"&&p.day=="1"){cny.push(n-day(y,1,1));break}}}
const wrap=(a,k)=>{let o="";for(let i=0;i<a.length;i+=k)o+="    "+a.slice(i,i+k).join(", ")+",\n";return o};
const fs=require("fs");
fs.writeFileSync(process.argv[2],`// Made by scripts/make-holiday-table.js from the calendars of ICU ${process.versions.icu}. Do not edit.
namespace calc

/// Chinese new year of each year from 1900 on, in days after the first of January.
pub const CHINESE_NEW_YEAR: [i64; ${cny.length}] = [
${wrap(cny,20)}]

/// Umm al-Qura years: the day of Ramadan's first, how many days later Eid al-Fitr is, and Eid al-Adha.
pub const ISLAMIC: [(i64, i64, i64); ${ys.length}] = [
${wrap(ys.map(y=>`(${start[y]}, ${eid[y]-start[y]}, ${adha[y]-start[y]})`),6)}]
`);

