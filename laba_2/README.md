# Лабораторная работа № 2. Компания по сбыту лекарственных препаратов

Объектная модель связывает закупку и входной контроль с учётом партий, продажей аптеке, доставкой, оплатой и возвратом. Данные демонстрации вымышлены. Цена хранится в копейках, объём измеряется в упаковках.

## Соответствие ТЗ

| Показатель | Требуется | В проекте |
| --- | ---: | ---: |
| Классы предметной области | ≥ 50 | 53 |
| Поля экземпляров | ≥ 150 | 242 |
| Содержательные поведения | ≥ 100 | 145 |
| Ассоциации | ≥ 30 | 129 |
| Специализированные исключения | ≥ 12 | 13 |

Классы и поля считаются в пяти заголовочных файлах модели. Исключения учтены отдельно от классов и полей, а базовый класс исключений указан отдельно от специализированных. Для поведений считаются перечисленные ниже методы с предметной логикой. Конструкторы, геттеры, поиск по одному идентификатору, вспомогательные функции и перегрузки одного имени в этом счёте пропущены.

Ассоциация учитывается один раз для каждой направленной пары классов, когда тип второго класса используется в поле или в параметре метода первого, в том числе внутри контейнера. Возвращаемые типы, параметры конструкторов, самоссылки и наследование в этом счёте пропущены.

## Запуск

Открой папку с `CMakeLists.txt` в CLion и выбери цель `pharma_demo` для демонстрации или `pharma_tests` для тестов. Нужен компилятор с C++20. Используется стандартная библиотека.

```sh
cmake -S . -B build
cmake --build build
cd build
ctest --output-on-failure
```

Демонстрация принимает три партии и резервирует восемь упаковок из партий с ближайшим сроком годности. Затем программа регистрирует отгрузку, проверяет температуру и вручение, учитывает частичную оплату и принимает одну упаковку в возврат. Сумма счёта 7560 копеек, кредит-нота 810 копеек, остаток к оплате 3750 копеек.

## Объектная модель

В строке класса указаны количество полей, число предметных методов и связанные классы. Под таблицей перечислены все поля и объявленные методы, включая служебные.

### Каталог, контрагенты и условия продаж

Интерфейс в `catalog.h`, реализация в `catalog.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Address` | 4 | 2 | — |
| `Contact` | 3 | 3 | — |
| `TemperatureRange` | 2 | 3 | — |
| `Manufacturer` | 5 | 1 | — |
| `Medicine` | 7 | 3 | `Manufacturer`, `TemperatureRange` |
| `Authorization` | 4 | 2 | `Medicine` |
| `Catalog` | 2 | 4 | `Authorization`, `Medicine` |
| `Supplier` | 6 | 2 | `Address`, `Contact`, `Medicine`, `TemperatureRange` |
| `Pharmacy` | 6 | 2 | `Address`, `Contact`, `Medicine` |
| `SupplyAgreement` | 5 | 3 | `Medicine`, `Supplier` |
| `CustomerAgreement` | 6 | 4 | `Pharmacy` |
| `Prescription` | 6 | 2 | `Medicine`, `Pharmacy` |
| `PriceTier` | 5 | 3 | `Medicine` |
| `PriceList` | 1 | 3 | `CustomerAgreement`, `Medicine`, `PriceTier` |

**`Address`.** Адрес для проверки места доставки и сопоставления маршрутных точек.

- Поля — `city`, `street`, `building`, `postalCode`.
- Предметные методы — `deliverable()`, `sameLocation()`.

**`Contact`.** Контакт сотрудника и проверка доступных каналов связи.

- Поля — `name`, `email`, `phone`.
- Предметные методы — `canEmail()`, `canCall()`, `reachable()`.

**`TemperatureRange`.** Допустимый диапазон в градусах Цельсия, проверка температуры и совместимости диапазонов.

- Поля — `minimum_`, `maximum_`.
- Предметные методы — `contains()`, `covers()`, `intersection()`.
- Остальные методы — `TemperatureRange()`.

**`Manufacturer`.** Производитель и период его допуска в учебной модели.

- Поля — `id`, `name`, `country`, `approvedFrom`, `approvedUntil`.
- Предметные методы — `approvedOn()`.

**`Medicine`.** Карточка препарата с производителем, фасовкой, температурой и минимальным остаточным сроком годности.

- Поля — `sku`, `name`, `manufacturer`, `unitsPerPack`, `storage`, `minimumShelfDays`, `prescriptionOnly`.
- Предметные методы — `validate()`, `sellableOn()`, `unitsIn()`.
- Остальные методы — `acceptsStorage()`.

**`Authorization`.** Допуск конкретного препарата к обороту и срок, оставшийся до его окончания.

- Поля — `number`, `sku`, `validFrom`, `validUntil`.
- Предметные методы — `permits()`, `expiresWithin()`.

**`Catalog`.** Регистр препаратов и допусков с поиском позиции, доступной к продаже, и списком истекающих допусков.

- Поля — `medicines_`, `authorizations_`.
- Предметные методы — `add()`, `authorize()`, `saleable()`, `expiringAuthorizations()`.
- Остальные методы — `find()`.

**`Supplier`.** Поставщик с адресом, контактом и возможностью соблюдать температуру перевозки.

- Поля — `id`, `name`, `address`, `contact`, `licenseUntil`, `transport`.
- Предметные методы — `eligibleOn()`, `canSupply()`.

**`Pharmacy`.** Аптека с проверкой срока допуска и возможности приобрести рецептурную позицию.

- Поля — `id`, `name`, `address`, `contact`, `licenseUntil`, `handlesPrescriptions`.
- Предметные методы — `eligibleOn()`, `canBuy()`.

**`SupplyAgreement`.** Договор закупки с минимальной партией, сроком поставки и проверкой даты приёмки.

- Поля — `supplierId`, `starts`, `ends`, `minimumPacks`, `leadDays`.
- Предметные методы — `permits()`, `deliveryDeadline()`, `onTime()`.

**`CustomerAgreement`.** Договор с аптекой, срок оплаты, скидка и лимит задолженности.

- Поля — `pharmacyId`, `starts`, `ends`, `termDays`, `creditLimit`, `discountBasisPoints`.
- Предметные методы — `activeFor()`, `dueOn()`, `discounted()`, `permitsCredit()`.

**`Prescription`.** Учебное разрешение на количество упаковок для конкретной аптеки и препарата.

- Поля — `number_`, `pharmacyId_`, `sku_`, `starts_`, `ends_`, `remainingPacks_`.
- Предметные методы — `permits()`, `consume()`.
- Остальные методы — `Prescription()`, `number()`, `remainingPacks()`.

**`PriceTier`.** Тариф для периода и минимального количества упаковок, проверка пересечения тарифов.

- Поля — `sku`, `starts`, `ends`, `minimumPacks`, `unitPrice`.
- Предметные методы — `validate()`, `applies()`, `conflicts()`.

**`PriceList`.** Выбор действующего тарифа с наибольшим подходящим минимальным количеством, расчёт цены со скидкой.

- Поля — `tiers_`.
- Предметные методы — `add()`, `quote()`, `activeFor()`.

### Закупки и склад

Интерфейс в `stock.h`, реализация в `stock.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Batch` | 7 | 3 | `Medicine` |
| `WarehouseZone` | 4 | 2 | `Medicine`, `TemperatureRange` |
| `Inspection` | 6 | 1 | `Batch`, `Medicine` |
| `PurchaseLine` | 3 | 2 | `Batch` |
| `PurchaseOrder` | 6 | 5 | `Catalog`, `GoodsReceipt`, `PurchaseLine`, `Supplier`, `SupplyAgreement` |
| `ReceiptLine` | 3 | 1 | `Batch`, `Catalog`, `Inspection` |
| `GoodsReceipt` | 4 | 3 | `PurchaseOrder`, `ReceiptLine` |
| `RecallNotice` | 5 | 2 | `Batch` |
| `StockLot` | 5 | 8 | `Batch`, `Medicine`, `RecallNotice`, `WarehouseZone` |
| `StockDemand` | 2 | 1 | — |
| `Allocation` | 4 | 1 | `StockLot` |
| `Reservation` | 4 | 3 | `Allocation` |
| `WriteOff` | 5 | 2 | `StockLot` |
| `Inventory` | 4 | 9 | `Catalog`, `GoodsReceipt`, `Medicine`, `PurchaseOrder`, `RecallNotice`, `Reservation`, `StockDemand`, `StockLot`, `WarehouseZone`, `WriteOff` |
| `ReorderRule` | 4 | 2 | `Inventory`, `Medicine` |

**`Batch`.** Партия с происхождением, сроком годности, объёмом и закупочной стоимостью.

- Поля — `code`, `sku`, `supplierId`, `produced`, `expires`, `packs`, `unitCost`.
- Предметные методы — `validate()`, `saleable()`, `acquisitionCost()`.

**`WarehouseZone`.** Зона хранения с вместимостью, температурой и признаком доступа к отбору.

- Поля — `code`, `temperatures`, `capacity`, `pickingAllowed`.
- Предметные методы — `freeSpace()`, `canStore()`.

**`Inspection`.** Результат приёмочного контроля по упаковке, температуре и объёму выборки.

- Поля — `batchCode`, `inspectedOn`, `sampledTemperature`, `checkedPacks`, `sealIntact`, `inspector`.
- Предметные методы — `approve()`.

**`PurchaseLine`.** Позиция закупки, расчёт стоимости и сопоставление поступившей партии.

- Поля — `sku`, `packs`, `unitCost`.
- Предметные методы — `amount()`, `accepts()`.

**`PurchaseOrder`.** Закупка от черновика и согласования договора до полной приёмки.

- Поля — `id_`, `supplier_`, `placed_`, `due_`, `status_`, `lines_`.
- Предметные методы — `add()`, `submit()`, `complete()`, `total()`, `lateOn()`.
- Остальные методы — `PurchaseOrder()`, `id()`, `supplier()`, `placed()`, `status()`, `lines()`.

**`ReceiptLine`.** Партия, результат контроля и назначенная зона для приёмки.

- Поля — `batch`, `inspection`, `zoneCode`.
- Предметные методы — `verify()`.

**`GoodsReceipt`.** Документ полной приёмки, контроль позиций и суммарной стоимости.

- Поля — `id_`, `purchaseId_`, `received_`, `lines_`.
- Предметные методы — `add()`, `match()`, `totalCost()`.
- Остальные методы — `GoodsReceipt()`, `received()`, `lines()`.

**`RecallNotice`.** Отзыв, который распространяется на указанную партию или на все партии препарата.

- Поля — `id`, `sku`, `batchCode`, `announced`, `reason`.
- Предметные методы — `validate()`, `applies()`.

**`StockLot`.** Фактический и зарезервированный остатки партии, блокировка, перемещение и списание.

- Поля — `batch_`, `zoneCode_`, `onHand_`, `reserved_`, `recalled_`.
- Предметные методы — `eligible()`, `available()`, `reserve()`, `release()`, `dispatch()`, `block()`, `moveTo()`, `removeUnsold()`.
- Остальные методы — `StockLot()`, `batch()`, `zoneCode()`, `onHand()`, `reserved()`, `recalled()`.

**`StockDemand`.** Положительная потребность в упаковках заданного препарата для резерва.

- Поля — `sku`, `packs`.
- Предметные методы — `validate()`.

**`Allocation`.** Часть резерва, привязанная к партии, позиции и зоне склада.

- Поля — `batchCode`, `sku`, `zoneCode`, `packs`.
- Предметные методы — `matches()`.

**`Reservation`.** Действующий в заданный период перечень партий для одного заказа.

- Поля — `orderId_`, `created_`, `expires_`, `allocations_`.
- Предметные методы — `add()`, `canShipOn()`, `totalPacks()`.
- Остальные методы — `Reservation()`, `orderId()`, `allocations()`.

**`WriteOff`.** Акт списания с проверкой основания и расчётом закупочной стоимости списания.

- Поля — `batchCode`, `packs`, `reason`, `recorded`, `approvedBy`.
- Предметные методы — `justifiedFor()`, `lossFor()`.

**`Inventory`.** Приёмка, отбор по ближайшему сроку годности, резервы, отгрузка и обработка отзывов.

- Поля — `zones_`, `lots_`, `reservations_`, `recalls_`.
- Предметные методы — `addZone()`, `receive()`, `available()`, `reserve()`, `release()`, `dispatch()`, `applyRecall()`, `moveLot()`, `writeOff()`.
- Остальные методы — `reservation()`, `lot()`, `zone()`, `occupied()`.

**`ReorderRule`.** Расчёт объёма пополнения по свободному остатку и крайней даты заказа.

- Поля — `sku`, `reorderPoint`, `targetStock`, `leadDays`.
- Предметные методы — `suggest()`, `latestOrderDay()`.

### Доставка и контроль температуры

Интерфейс в `delivery.h`, реализация в `delivery.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `Carrier` | 4 | 1 | `Contact` |
| `Courier` | 5 | 1 | `Carrier`, `Contact` |
| `Vehicle` | 5 | 1 | `Carrier`, `Parcel`, `TemperatureRange` |
| `RouteStop` | 4 | 3 | `Address`, `Pharmacy` |
| `DeliveryRoute` | 3 | 3 | `Address`, `Pharmacy`, `RouteStop` |
| `TemperatureSample` | 4 | 2 | — |
| `TemperatureLog` | 2 | 3 | `TemperatureRange`, `TemperatureSample` |
| `Parcel` | 4 | 2 | `Allocation`, `TemperatureRange` |
| `DispatchPlan` | 6 | 1 | `Carrier`, `Courier`, `DeliveryRoute`, `Parcel`, `Pharmacy`, `Vehicle` |
| `DeliveryProof` | 6 | 1 | `DispatchPlan`, `Parcel`, `Pharmacy` |
| `Shipment` | 6 | 4 | `DeliveryProof`, `DispatchPlan`, `Parcel`, `Pharmacy`, `TemperatureLog`, `TemperatureSample` |
| `DeliveryQuote` | 5 | 1 | `DispatchPlan`, `Parcel` |
| `DeliveryPerformance` | 5 | 2 | `Shipment` |

**`Carrier`.** Перевозчик с действующим допуском и контактом диспетчера.

- Поля — `id`, `name`, `dispatcher`, `approvedUntil`.
- Предметные методы — `approvedOn()`.

**`Courier`.** Курьер с проверкой привязки к перевозчику, связи и срока обучения.

- Поля — `id`, `name`, `carrierId`, `contact`, `trainingUntil`.
- Предметные методы — `qualifiesFor()`.

**`Vehicle`.** Транспорт с ограничениями по вместимости, температуре и дате осмотра.

- Поля — `plate`, `carrierId`, `capacity`, `compartment`, `inspectionUntil`.
- Предметные методы — `canCarry()`.

**`RouteStop`.** Точка доставки в конкретную аптеку и согласованное окно дат.

- Поля — `pharmacyId`, `destination`, `earliest`, `latest`.
- Предметные методы — `validate()`, `matches()`, `inWindow()`.

**`DeliveryRoute`.** Маршрут с адресом отправления и упорядоченными точками.

- Поля — `id_`, `origin_`, `stops_`.
- Предметные методы — `add()`, `canDepartFor()`, `stopsIn()`.
- Остальные методы — `DeliveryRoute()`, `stopFor()`, `id()`.

**`TemperatureSample`.** Замер с датой, минутой, значением и идентификатором датчика.

- Поля — `measured`, `minuteOfDay`, `celsius`, `probeId`.
- Предметные методы — `validate()`, `earlierThan()`.

**`TemperatureLog`.** Хронологический журнал замеров, проверка покрытия рейса и температурных отклонений.

- Поля — `plate_`, `samples_`.
- Предметные методы — `append()`, `passed()`, `excursions()`.
- Остальные методы — `TemperatureLog()`.

**`Parcel`.** Опечатанная упаковка из зарезервированных партий с общим допустимым диапазоном температур.

- Поля — `label_`, `seal_`, `contents_`, `acceptedRange_`.
- Предметные методы — `totalPacks()`, `acceptsSeal()`.
- Остальные методы — `Parcel()`, `packsFrom()`, `label()`, `acceptedRange()`.

**`DispatchPlan`.** План рейса с перевозчиком, курьером, машиной и маршрутом для конкретной отправки.

- Поля — `shipmentId`, `carrier`, `courier`, `vehicle`, `route`, `departed`.
- Предметные методы — `verify()`.

**`DeliveryProof`.** Подтверждение аптеки с датой, подписантом и состоянием пломбы.

- Поля — `shipmentId`, `pharmacyId`, `received`, `signedBy`, `seal`, `intact`.
- Предметные методы — `acknowledges()`.

**`Shipment`.** Отправление с журналом температуры, проверкой вручения и срока возврата.

- Поля — `orderId_`, `pharmacy_`, `parcel_`, `plan_`, `log_`, `proof_`.
- Предметные методы — `record()`, `deliver()`, `canReturnOn()`, `late()`.
- Остальные методы — `Shipment()`, `temperatureExcursions()`, `id()`, `orderId()`, `pharmacy()`, `parcel()`, `departed()`, `delivered()`.

**`DeliveryQuote`.** Тариф перевозчика на маршрут, расчёт фиксированной и переменной части цены.

- Поля — `carrierId`, `routeId`, `validUntil`, `flatCharge`, `chargePerPack`.
- Предметные методы — `amountFor()`.

**`DeliveryPerformance`.** Отчёт по соблюдению сроков и температурным отклонениям за период.

- Поля — `from_`, `until_`, `delivered_`, `late_`, `excursions_`.
- Предметные методы — `include()`, `onTimePercent()`.
- Остальные методы — `DeliveryPerformance()`, `excursions()`.

### Продажи, расчёты и возвраты

Интерфейс в `sales.h`, реализация в `sales.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `SalesLine` | 4 | 2 | `Medicine`, `Pharmacy`, `Prescription` |
| `SalesOrder` | 5 | 7 | `Catalog`, `CustomerAgreement`, `Pharmacy`, `PriceList`, `SalesLine` |
| `InvoiceLine` | 4 | 1 | — |
| `Payment` | 5 | 1 | `Invoice` |
| `CreditNote` | 5 | 1 | `Invoice` |
| `Invoice` | 7 | 7 | `CreditNote`, `InvoiceLine`, `Payment` |
| `ReceivableAccount` | 4 | 6 | `CreditNote`, `Invoice`, `Payment`, `SalesReport` |
| `ReturnLine` | 4 | 1 | `Invoice`, `Shipment` |
| `ReturnRequest` | 5 | 3 | `Invoice`, `ReturnLine`, `Shipment` |
| `SalesReport` | 5 | 2 | `CreditNote`, `Invoice` |

**`SalesLine`.** Позиция продажи с зафиксированной ценой и расходованием разрешённого количества по рецепту.

- Поля — `sku`, `packs`, `unitPrice`, `prescriptionNumber`.
- Предметные методы — `amount()`, `consumePrescription()`.

**`SalesOrder`.** Заказ аптеки с расчётом суммы, заявкой на склад, кредитной проверкой и переходами состояний.

- Поля — `id_`, `pharmacy_`, `placed_`, `status_`, `lines_`.
- Предметные методы — `add()`, `total()`, `stockDemands()`, `checkCredit()`, `markReserved()`, `markDispatched()`, `cancel()`.
- Остальные методы — `SalesOrder()`, `id()`, `pharmacy()`, `placed()`, `status()`, `lines()`.

**`InvoiceLine`.** Позиция счёта с сохранённой ценой и расчётом возвратной суммы.

- Поля — `sku`, `description`, `packs`, `unitPrice`.
- Предметные методы — `refundable()`.
- Остальные методы — `amount()`.

**`Payment`.** Платёж с проверкой привязки ко счёту, даты, назначения и суммы.

- Поля — `id`, `invoiceId`, `amount`, `posted`, `bankReference`.
- Предметные методы — `verify()`.

**`CreditNote`.** Кредит-нота, уменьшающая стоимость счёта по принятому возврату.

- Поля — `id`, `invoiceId`, `returnId`, `amount`, `issued`.
- Предметные методы — `verify()`.

**`Invoice`.** Счёт со сроком оплаты, начислениями, оплатой, кредитами, просрочкой и суммой к возврату.

- Поля — `id_`, `pharmacyId_`, `issued_`, `due_`, `lines_`, `paid_`, `credited_`.
- Предметные методы — `total()`, `balance()`, `refundDue()`, `refundable()`, `overdue()`, `applyPayment()`, `applyCredit()`.
- Остальные методы — `Invoice()`, `id()`, `pharmacyId()`, `issued()`, `due()`, `credited()`.

**`ReceivableAccount`.** Реестр счетов, платежей и кредит-нот одной аптеки с расчётом задолженности.

- Поля — `pharmacyId_`, `invoices_`, `payments_`, `credits_`.
- Предметные методы — `open()`, `pay()`, `credit()`, `outstanding()`, `overdueTotal()`, `reportTo()`.
- Остальные методы — `ReceivableAccount()`, `invoice()`, `editableInvoice()`.

**`ReturnLine`.** Количество и причина возврата конкретной отгруженной партии.

- Поля — `sku`, `batchCode`, `packs`, `reason`.
- Предметные методы — `fits()`.
- Остальные методы — `creditFor()`.

**`ReturnRequest`.** Заявка на возврат с проверкой доставки, допустимого срока, партий и расчётом суммы.

- Поля — `id_`, `shipmentId_`, `pharmacyId_`, `filed_`, `lines_`.
- Предметные методы — `add()`, `verify()`, `creditFor()`.
- Остальные методы — `ReturnRequest()`, `packsFrom()`, `id()`, `shipmentId()`, `filed()`, `lines()`.

**`SalesReport`.** Число выставленных счетов, продажи, кредит-ноты и итог за период.

- Поля — `from_`, `until_`, `invoiceCount_`, `gross_`, `credits_`.
- Предметные методы — `include()` (2 перегрузки), `net()`.
- Остальные методы — `SalesReport()`, `invoiceCount()`, `gross()`, `credits()`.

### Компания

Интерфейс в `pharma.h`, реализация в `pharma.cpp`.

| Класс | Поля | Предметные методы | Ассоциации |
| --- | ---: | ---: | --- |
| `SalesCompany` | 7 | 7 | `Catalog`, `CustomerAgreement`, `DeliveryProof`, `DispatchPlan`, `GoodsReceipt`, `Inventory`, `Payment`, `Prescription`, `PriceList`, `PurchaseOrder`, `ReceivableAccount`, `ReturnRequest`, `SalesOrder`, `Shipment`, `TemperatureSample` |

**`SalesCompany`.** Координирует приёмку, резерв, отгрузку, расчёт по возврату и отчёты. При неуспехе отгрузки резерв, счёт и рецепты сохраняют согласованное состояние.

- Поля — `name_`, `catalog_`, `prices_`, `inventory_`, `shipments_`, `accounts_`, `returns_`.
- Предметные методы — `receive()`, `reserve()`, `cancel()`, `dispatch()`, `acceptReturn()`, `salesReport()`, `deliveryReport()`.
- Остальные методы — `SalesCompany()`, `catalog()`, `prices()`, `inventory()`, `name()`, `recordTemperature()`, `deliver()`, `postPayment()`, `shipment()`, `account()`, `editableShipment()`, `editableAccount()`, `dispatched()`.

## Исключения

Иерархия объявлена в `errors.h`. Специализированные классы наследуют конструктор `PharmaError`.

| Класс | Когда применяется |
| --- | --- |
| `PharmaError` | Общий предок для исключений проекта, наследует std::runtime_error. |
| `ValidationError` | Недопустимая дата, количество, диапазон или денежное значение. |
| `NotFoundError` | Препарат, тариф, партия, резерв, счёт или отправление отсутствуют. |
| `DuplicateError` | Повтор ключа либо конфликт тарифов одного уровня. |
| `AuthorizationError` | Истёк или отсутствует допуск препарата либо договор аптеки. |
| `PurchaseError` | Договор поставки или документ приёмки расходится с закупкой. |
| `QualityError` | Партия не прошла входной контроль качества. |
| `StorageError` | Зона хранения, вместимость, температура или перемещение недопустимы. |
| `StockError` | Недостаточно доступных упаковок, партия отозвана или резерв просрочен. |
| `PrescriptionError` | Рецепт отсутствует, истёк либо не покрывает нужную аптеку, позицию или количество. |
| `OrderStateError` | Текущее состояние заказа не допускает операцию. |
| `PaymentError` | Нарушен лимит кредита либо неверны параметры счёта, платежа или кредит-ноты. |
| `DeliveryError` | Транспорт, маршрут, замеры температуры или доказательство вручения не прошли проверку. |
| `ReturnError` | Возврат не соответствует отгрузке, сроку, партии или допустимому количеству. |
