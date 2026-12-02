// Prueba rápida: 3 jugadores, invitaciones, cambios, cursores y cambio de anfitrión.
// Uso: node server.js  (en otra terminal)  y luego  node test.js
const BASE = process.env.URL || "http://localhost:3000";

async function post(path, body) {
    const r = await fetch(BASE + path, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
    });
    return [r.status, await r.json()];
}

function assert(cond, msg) {
    if (!cond) { console.error("FALLÓ:", msg); process.exit(1); }
    console.log("ok -", msg);
}

async function hello(id, name) {
    const [s, d] = await post("/hello", { accountID: id, username: name, version: "v1.7.0" });
    assert(s === 200, `hello ${name}`);
    return { ...d, since: 0, accountID: id, name };
}

async function poll(c) {
    const [s, d] = await post("/poll", { client: c.client, token: c.token, since: c.since });
    assert(s === 200, `poll ${c.name}`);
    if (d.events.length) c.since = d.events[d.events.length - 1].seq;
    return d.events;
}

(async () => {
    const a = await hello(1, "Dani");
    const b = await hello(2, "Amigo1");
    const c = await hello(3, "Amigo2");
    const auth = (x) => ({ client: x.client, token: x.token });

    let [s, d] = await post("/online", { ...auth(a), accountIDs: [2, 3, 99] });
    assert(s === 200 && d.online.length === 2, "online muestra 2 amigos");

    [s, d] = await post("/room/create", { ...auth(a), levelName: "Mi nivel", header: "kS38,xx", objects: [["a:1", "1,1,2,15,3,15"]] });
    assert(s === 200 && d.roomId, "crear sala");
    const roomId = d.roomId;

    [s, d] = await post("/room/join", { ...auth(c), roomId });
    assert(s === 403, "sin invitación no se puede entrar");

    [s, d] = await post("/room/invite", { ...auth(a), accountID: 2 });
    assert(s === 200, "invitar por cuenta");
    [s, d] = await post("/room/invite", { ...auth(a), username: "amigo2" });
    assert(s === 200, "invitar por nombre");

    let ev = await poll(b);
    assert(ev.some((e) => e.type === "invite" && e.roomId === roomId), "le llega la invitación");

    [s, d] = await post("/room/join", { ...auth(b), roomId });
    assert(s === 200 && d.objects.length === 1 && d.header === "kS38,xx", "entrar recibe el nivel");
    [s, d] = await post("/room/join", { ...auth(c), roomId });
    assert(s === 200 && d.members.length === 3, "3 en la sala");

    ev = await poll(a);
    assert(ev.filter((e) => e.type === "join").length === 2, "anfitrión ve que entraron 2");

    await post("/room/ops", { ...auth(b), ops: [{ t: "a", id: "b:1", s: "1,8,2,45,3,15" }, { t: "m", id: "a:1", s: "1,1,2,30,3,15" }] });
    ev = await poll(a);
    const ops = ev.find((e) => e.type === "ops");
    assert(ops && ops.ops.length === 2 && ops.from === b.client, "anfitrión recibe los cambios");
    ev = await poll(b);
    assert(ev.some((e) => e.type === "ops" && e.from === b.client), "el que cambió recibe su eco");

    await post("/room/cursor", { ...auth(c), x: 10, y: 20 });
    await post("/room/cursor", { ...auth(c), x: 30, y: 40 });
    ev = await poll(a);
    const cur = ev.filter((e) => e.type === "cursor");
    assert(cur.length === 1 && cur[0].x === 30, "cursores se fusionan");

    await post("/room/leave", auth(a));
    ev = await poll(b);
    const lv = ev.find((e) => e.type === "leave");
    assert(lv && lv.owner === b.client, "si el anfitrión se va, otro toma su lugar");

    await post("/room/ops", { ...auth(c), ops: [{ t: "d", id: "a:1" }] });
    const d2 = await hello(4, "Nuevo");
    await post("/room/invite", { ...auth(b), accountID: 4 });
    [s, d] = await post("/room/join", { ...auth(d2), roomId });
    assert(s === 200 && d.objects.length === 1 && d.objects[0][0] === "b:1", "el que entra tarde recibe el estado actual");

    // long poll espera y se despierta
    const t0 = Date.now();
    const p = poll(a);
    setTimeout(() => post("/room/invite", { ...auth(b), accountID: 1 }), 300);
    ev = await p;
    assert(ev.some((e) => e.type === "invite") && Date.now() - t0 < 5000, "long poll se despierta al instante");

    // voz: lo que manda uno llega a los demás pero no a él mismo
    ev = await poll(b); // limpia lo pendiente
    [s, d] = await post("/room/voice", { ...auth(c), n: 1, d: "f39/fw==" });
    assert(s === 200, "voz aceptada");
    [s] = await post("/room/voice", { ...auth(c), n: 2, d: "<malo>" });
    assert(s === 400, "voz inválida se rechaza");
    ev = await poll(b);
    assert(ev.some((e) => e.type === "voice" && e.d === "f39/fw==" && e.from === c.client), "el amigo recibe la voz");
    [s, d] = await post("/poll", { client: c.client, token: c.token, since: c.since });
    assert(!d.events.some((e) => e.type === "voice"), "quien habla no se oye a sí mismo");

    // mods viejos (sin versión o menor) no pueden entrar a salas
    {
        const [s0, d0] = await post("/hello", { accountID: 999001, username: "Viejo" });
        const old = { client: d0.client, token: d0.token };
        const [s1, d1] = await post("/room/create", { ...old, levelName: "x", objects: [] });
        assert(s1 === 400 && String(d1.error).includes("desactualizado"), "un mod sin versión no entra a salas");
        const [s2, d2] = await post("/hello", { accountID: 999002, username: "Viejo2", version: "v1.6.5" });
        const [s3] = await post("/room/create", { client: d2.client, token: d2.token, levelName: "x", objects: [] });
        assert(s3 === 400, "la v1.6.5 tampoco entra");
    }

    // copiar y pegar encima (mismo objeto, misma posición) SÍ se permite
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "a", id: "cpA", s: "1,8,2,500,3,500,21,3" }] });
    await poll(c);
    [s] = await post("/room/ops", { ...auth(c), ops: [{ t: "a", id: "cpB", s: "1,8,2,500,3,500,21,3" }] });
    ev = await poll(b);
    assert(ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "cpB")), "copy+paste encima de otro sí pasa");
    // fantasma: b mueve un objeto 2 unidades y c manda el viejo como nuevo -> se rechaza
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "m", id: "cpA", s: "1,8,2,502,3,500,21,3" }] });
    await poll(c);
    [s] = await post("/room/ops", { ...auth(c), ops: [{ t: "a", id: "ghost1", s: "1,8,2,500,3,500,21,3" }] });
    ev = await poll(c);
    if (!ev.some((e) => e.type === "dup")) ev = ev.concat(await poll(c));
    assert(ev.some((e) => e.type === "dup" && e.ids.includes("ghost1")), "el fantasma del objeto viejo se rechaza");
    // lo que borras tú y deshaces tú sí vuelve
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "d", id: "cpA" }] });
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "a", id: "undoA", s: "1,8,2,502,3,500,21,3" }] });
    ev = await poll(c);
    assert(ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "undoA")), "deshacer lo que borraste tú sí pasa");
    // mover el original un poco es normal
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "m", id: "undoA", s: "1,8,2,505,3,500,21,3" }] });
    ev = await poll(c);
    assert(ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "undoA")), "mover un objeto sigue permitido");

    // bloqueos: lo que b tiene seleccionado, c no lo puede seleccionar ni cambiar
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "a", id: "lockA", s: "1,9,2,900,3,900,21,5" }] });
    await poll(c); await poll(b);
    [s] = await post("/room/select", { ...auth(b), ids: ["lockA"] });
    [s] = await post("/room/select", { ...auth(c), ids: ["lockA"] });
    ev = await poll(c);
    if (!ev.some((e) => e.type === "denied")) ev = ev.concat(await poll(c));
    assert(ev.some((e) => e.type === "denied" && e.ids.includes("lockA")), "c no puede seleccionar lo que b usa");
    [s] = await post("/room/ops", { ...auth(c), ops: [{ t: "m", id: "lockA", s: "1,9,2,950,3,900,21,5" }] });
    ev = await poll(b);
    assert(!ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "lockA")), "c no puede mover lo que b usa");
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "m", id: "lockA", s: "1,9,2,960,3,900,21,5" }] });
    ev = await poll(c);
    assert(ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "lockA" && o.s.includes("960"))), "b sí puede mover lo suyo");
    [s] = await post("/room/select", { ...auth(b), ids: [] });
    [s] = await post("/room/select", { ...auth(c), ids: ["lockA"] });
    ev = await poll(c);
    assert(!ev.some((e) => e.type === "denied"), "al soltar, c ya lo puede seleccionar");
    [s] = await post("/room/select", { ...auth(c), ids: [] });
    await poll(b);

    // seguridad: un lote grande (pegar) pasa, una inundación se bloquea solo a quien la manda
    const mk = (p, n, k = 999) => Array.from({ length: n }, (_, i) => ({ t: "a", id: p + i, s: `1,${i + 1},2,${i * 30},3,${k}` }));
    await poll(b); await poll(c);
    [s] = await post("/room/ops", { ...auth(b), ops: mk("pasteB", 1500) });
    ev = await poll(c);
    assert(ev.some((e) => e.type === "ops" && e.ops.length === 1500), "pegar 1500 objetos sí pasa");
    [s] = await post("/room/ops", { ...auth(c), ops: mk("floodC", 3000, 555) });
    ev = await poll(c);
    const dupEv = ev.filter((e) => e.type === "dup").flatMap((e) => e.ids);
    assert(dupEv.length === 0, "c todavía tiene cubeta para 3000");
    [s] = await post("/room/ops", { ...auth(c), ops: mk("floodC2_", 3000, 777) });
    ev = await poll(c);
    if (!ev.some((e) => e.type === "dup")) ev = ev.concat(await poll(c));
    const rej = ev.filter((e) => e.type === "dup").flatMap((e) => e.ids);
    assert(rej.length >= 1500, "la inundación de c se rechaza y se le avisa (" + rej.length + ")");
    [s] = await post("/room/ops", { ...auth(b), ops: [{ t: "a", id: "bOk", s: "1,7,2,7,3,7" }] });
    ev = await poll(c);
    assert(ev.some((e) => e.type === "ops" && e.ops.some((o) => o.id === "bOk")), "b no se ve afectado por el bloqueo de c");
    const dbg = await (await fetch(BASE + "/debug")).json();
    assert(JSON.stringify(dbg.salas).includes("rechazados"), "el /debug muestra el autor y sus rechazados");

    // al crear otra sala se sale de la vieja solo
    {
        const x = await hello(777001, "Cambiador");
        const ax = { client: x.client, token: x.token };
        let [s1, d1] = await post("/room/create", { ...ax, levelName: "uno", objects: [] });
        assert(s1 === 200 && d1.roomId, "crea la primera sala");
        let [s2, d2] = await post("/room/create", { ...ax, levelName: "dos", objects: [] });
        assert(s2 === 200 && d2.roomId && d2.roomId !== d1.roomId, "crear otra sala ya no da error: sale de la vieja solo");
    }

    console.log("\nTodo bien ✔");
    process.exit(0);
})();
