#pragma once
// Embedded web UI: a single HTML page (inline CSS/JS) served by Drogon
// at GET /. The page calls the existing JSON API with fetch(); the API
// endpoints are unchanged. No external assets, so no static-file setup.
namespace webui {
inline const char* indexHtml() {
    return R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Notes</title>
<style>*{box-sizing:border-box}body{font-family:system-ui,sans-serif;max-width:860px;margin:2rem auto;padding:0 1rem;color:#1a1a2e;background:#f7f7fa}h1{margin-bottom:.2rem}.sub{color:#555;margin-top:0}form,.card{background:#fff;border:1px solid #ddd;border-radius:10px;padding:1rem;margin:1rem 0}label{display:block;font-size:.85rem;font-weight:600;margin:.6rem 0 .2rem}input,textarea,select{width:100%;padding:.55rem;border:1px solid #bbb;border-radius:6px;font:inherit}button{background:#2456c8;color:#fff;border:0;border-radius:6px;padding:.55rem 1rem;cursor:pointer;margin:.6rem .4rem 0 0}button.secondary{background:#e8eaf2;color:#1a1a2e}button.danger{background:#b3261e}.row{display:flex;gap:.6rem;flex-wrap:wrap}.row>*{flex:1}.meta{color:#666;font-size:.85rem}#msg{min-height:1.2em;color:#2456c8}code{background:#eef;padding:.1rem .3rem;border-radius:4px}table{width:100%;border-collapse:collapse}td,th{padding:.45rem;border-bottom:1px solid #eee;text-align:left}</style></head><body><h1>Notes</h1><p class="sub">Web UI over the JSON API at <code>/notes</code>.</p>
<p id="msg" role="status"></p><form id="f"><input type="hidden" id="id"><label>Title<input id="title" required maxlength="200"></label>
<label>Body<textarea id="nbody" rows="4" maxlength="10000"></textarea></label>
<label>Tags (comma separated)<input id="tags" placeholder="home, exam"></label>
<button type="submit">Save note</button><button type="button" class="secondary" id="resetBtn">Clear</button></form>
<form id="filter"><div class="row"><label>Search<input id="search"></label><label>Tag<input id="tag"></label></div>
<button type="submit">Filter</button></form><div id="list"></div><script>const esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));const msg=t=>document.getElementById('msg').textContent=t;async function api(p,o){o=o||{};o.headers=Object.assign({},o.headers);const k=localStorage.getItem('appApiKey');if(k)o.headers['X-Api-Key']=k;const r=await fetch(p,o);if(r.status===401){const entered=prompt('API key required');if(entered){localStorage.setItem('appApiKey',entered);return api(p,o);}}const d=await r.json().catch(()=>({}));if(!r.ok)throw new Error(d.error||('HTTP '+r.status));return d;}let notes=[];
async function load(){const q=new URLSearchParams({search:search.value,tag:tag.value});notes=await api('/notes?'+q);
list.innerHTML=notes.map(n=>`<div class="card"><strong>${esc(n.title)}</strong> <span class="meta">#${n.id} ${esc((n.tags||[]).join(', '))}</span><p>${esc(n.body)}</p><button class="secondary" onclick="edit(${n.id})">Edit</button><button class="danger" onclick="del(${n.id})">Delete</button></div>`).join('')||'<p>No notes yet.</p>';}
window.edit=id=>{const n=notes.find(x=>x.id===id);document.getElementById('id').value=id;title.value=n.title;nbody.value=n.body;tags.value=(n.tags||[]).join(', ');scrollTo(0,0);};
window.del=async id=>{try{await api('/notes/'+id,{method:'DELETE'});msg('Deleted');load();}catch(e){msg(e.message);}};
f.onsubmit=async e=>{e.preventDefault();const id=document.getElementById('id').value;
const payload={title:title.value,body:nbody.value,tags:tags.value.split(',').map(s=>s.trim()).filter(Boolean)};
try{await api(id?'/notes/'+id:'/notes',{method:id?'PUT':'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)});f.reset();document.getElementById('id').value='';msg('Saved');load();}catch(err){msg(err.message);}};
resetBtn.onclick=()=>{f.reset();document.getElementById('id').value='';};
filter.onsubmit=e=>{e.preventDefault();load().catch(err=>msg(err.message));};load().catch(e=>msg(e.message));</script></body></html>)HTML";
}
}  // namespace webui
