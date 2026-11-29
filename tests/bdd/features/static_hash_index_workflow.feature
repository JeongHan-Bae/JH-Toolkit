Feature: A frozen configuration index serves runtime lookups

  Scenario Outline: Loaded settings remain distinguishable after freezing
    Given configuration entries <entries> using <mode> hashing
    When the settings are frozen into a runtime array index
    Then lookup of <query> yields <expected>

    Examples:
      | entries                     | mode     | query    | expected |
      | apple:3,banana:7,pear:5     | default  | apple    | 3        |
      | apple:3,banana:7,pear:5     | default  | banana   | 7        |
      | apple:3,banana:7,pear:5     | default  | grape    | missing  |
      | alpha:11,beta:13,delta:17   | constant | alpha    | 11       |
      | alpha:11,beta:13,delta:17   | constant | beta     | 13       |
      | alpha:11,beta:13,delta:17   | constant | gamma    | missing  |
      | empty                       | default  | unknown  | missing  |
      | region-a:42,region-b:19     | member   | region-a | 42       |
      | region-a:42,region-b:19     | member   | region-b | 19       |
