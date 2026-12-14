// Teste de host do overlay Swift do CoreData.framework do mOS (userland/frameworks/CoreData/CoreData.swift) contra o
// Core Data do macOS. O tools/coredata_dylib_hosttest.sh compila este programa duas vezes: com o CoreData do SDK (o
// oráculo) e com o overlay do mOS (-D MOS_HOST_TEST) sobre os .m do mOS e a loja SQLite do libSystem. As duas saídas
// têm de ser iguais linha a linha. Uso: coredata_swift_hosttest <pasta temporária>
import CoreData
import Foundation

let pasta = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : NSTemporaryDirectory()

func atributo(_ nome: String, _ tipo: NSAttributeDescription.AttributeType) -> NSAttributeDescription {
    let a = NSAttributeDescription()
    a.name = nome
    a.type = tipo
    a.isOptional = true
    return a
}

let entidade = NSEntityDescription()
entidade.name = "Item"
entidade.managedObjectClassName = "NSManagedObject"
let titulo = atributo("titulo", .string)
let obrigatorio = atributo("codigo", .integer64)
entidade.properties = [titulo, obrigatorio, atributo("n", .integer64)]
let modelo = NSManagedObjectModel()
modelo.entities = [entidade]

// tipos e constantes da parte Swift
print("tipos:", NSPersistentStore.StoreType.sqlite.rawValue, NSPersistentStore.StoreType.inMemory.rawValue,
      NSPersistentStore.StoreType.binary.rawValue, NSPersistentStore.StoreType.xml.rawValue)
print("atributos:", titulo.type.rawValue.rawValue, obrigatorio.type == .integer64, NSAttributeDescription.AttributeType.uuid.rawValue.rawValue,
      NSAttributeDescription.AttributeType.composite.rawValue.rawValue)
print("concorrência:", NSManagedObjectContext.ConcurrencyType.mainQueue.rawValue.rawValue,
      NSManagedObjectContext.ConcurrencyType.privateQueue.rawValue.rawValue)
print("avisos:", NSManagedObjectContext.willSaveObjectsNotification.rawValue, NSManagedObjectContext.didSaveObjectsNotification.rawValue,
      NSManagedObjectContext.didChangeObjectsNotification.rawValue, NSManagedObjectContext.didSaveObjectIDsNotification.rawValue)
print("chaves:", NSManagedObjectContext.NotificationKey.insertedObjects.rawValue, NSManagedObjectContext.NotificationKey.queryGeneration.rawValue,
      NSManagedObjectContext.NotificationKey.deletedObjectIDs.rawValue)
print("erros:", CocoaError.Code.validationMissingMandatoryProperty.rawValue, CocoaError.Code.persistentStoreSave.rawValue,
      CocoaError.persistentStoreInvalidTypeError.rawValue, CocoaError.sqliteError.rawValue, CocoaError.Code.coreData.rawValue)

// loja SQLite pela forma tipada do coordenador
let coord = NSPersistentStoreCoordinator(managedObjectModel: modelo)
let url = URL(fileURLWithPath: pasta).appendingPathComponent("swift.sqlite")
do {
    let loja = try coord.addPersistentStore(type: .sqlite, at: url)
    print("loja:", loja.type)
} catch {
    print("loja: erro", error)
}

let ctx = NSManagedObjectContext(.mainQueue)
ctx.persistentStoreCoordinator = coord
print("contexto:", ctx.concurrencyType.rawValue)
for i in 0..<5 {
    let o = NSManagedObject(entity: entidade, insertInto: ctx)
    o.setValue("item \(i)", forKey: "titulo")
    o.setValue(i, forKey: "n")
}
do { try ctx.save(); print("save: ok") } catch { print("save: erro", (error as NSError).code) }

let pedido = NSFetchRequest<NSManagedObject>(entityName: "Item")
pedido.sortDescriptors = [NSSortDescriptor(key: "n", ascending: false)]
do {
    let objs = try ctx.fetch(pedido)
    print("fetch:", objs.count, objs.map { $0.value(forKey: "titulo") as? String ?? "nil" }.joined(separator: ","))
    print("count:", try ctx.count(for: pedido))
    pedido.predicate = NSPredicate(format: "n >= 3")
    print("count com predicado:", try ctx.count(for: pedido))
    let id = objs[0].objectID
    print("uri:", coord.managedObjectID(for: id.uriRepresentation().absoluteString) == id,
          coord.managedObjectID(for: "x-coredata://nada/Item/p999") == nil)
} catch {
    print("fetch: erro", error)
}

let genérico = NSFetchRequest<NSFetchRequestResult>(entityName: "Item")
genérico.resultType = .countResultType
if let r = try? ctx.fetch(genérico) { print("fetch genérico:", r.count, (r.first as? NSNumber)?.intValue ?? -1) }
let porId = NSFetchRequest<NSManagedObjectID>(entityName: "Item")
porId.resultType = .managedObjectIDResultType
print("fetch de ids:", (try? ctx.fetch(porId))?.count ?? -1)

let meta = try? NSPersistentStoreCoordinator.metadataForPersistentStore(type: .sqlite, at: url)
print("metadados:", meta?["NSStoreType"] as? String ?? "nil", meta?["NSStoreUUID"] is String)
print("performAndWait:", ctx.performAndWait { 40 + 2 }, coord.performAndWait { "c" })

// erro tipado ao gravar um atributo obrigatório vazio
let entidade2 = NSEntityDescription()
entidade2.name = "Exigente"
entidade2.managedObjectClassName = "NSManagedObject"
let exigido = NSAttributeDescription()
exigido.name = "nome"
exigido.type = .string
exigido.isOptional = false
entidade2.properties = [exigido]
let modelo2 = NSManagedObjectModel()
modelo2.entities = [entidade2]
let coord2 = NSPersistentStoreCoordinator(managedObjectModel: modelo2)
_ = try? coord2.addPersistentStore(type: .inMemory, at: URL(fileURLWithPath: "/dev/null"))
let ctx2 = NSManagedObjectContext(.privateQueue)
ctx2.persistentStoreCoordinator = coord2
_ = NSManagedObject(entity: entidade2, insertInto: ctx2)
do {
    try ctx2.save()
    print("validação: gravou")
} catch let e as CocoaError {
    print("validação:", e.code == .validationMissingMandatoryProperty, e.validationKey ?? "nil")
} catch {
    print("validação: outro erro", error)
}

// as formas async
let sem = DispatchSemaphore(value: 0)
let fila = NSManagedObjectContext(.privateQueue)   // a fila principal fica presa no semáforo abaixo
fila.persistentStoreCoordinator = coord
Task {
    let v = await fila.perform { 7 }
    let w = try? await fila.perform(schedule: .enqueued) { 8 }
    let x = await coord.perform { 9 }
    print("perform:", v, w ?? -1, x)
    sem.signal()
}
sem.wait()

try? coord.destroyPersistentStore(at: url, type: .sqlite)
print("destroy:", FileManager.default.fileExists(atPath: url.path))

// quem atendeu as classes (o .sh confere que o binário do mOS usou as suas, não o Core Data do sistema)
if let img = class_getImageName(NSManagedObjectContext.self) {
    FileHandle.standardError.write("imagem: \(String(cString: img))\n".data(using: .utf8)!)
}
