Feature: A catalog uses an ordered index over stable values

  Scenario Outline: A catalog resolves products after building its ordered index
    Given catalog entries <entries> using <mode> hashing
    When the catalog index is built
    Then catalog lookup of <query> yields <expected>

    Examples:
      | entries                    | mode     | query   | expected |
      | apple:3,pear:5,banana:7    | default  | apple   | 3        |
      | apple:3,pear:5,banana:7    | default  | pear    | 5        |
      | apple:3,pear:5,banana:7    | default  | missing | missing  |
      | alpha:11,beta:13,delta:17  | constant | alpha   | 11       |
      | alpha:11,beta:13,delta:17  | constant | beta    | 13       |
      | alpha:11,beta:13,delta:17  | constant | gamma   | missing  |
      | empty                      | default  | apple   | missing  |

  Scenario: Duplicate product names are rejected when building the catalog
    Given catalog entries apple:3,apple:5 using default hashing
    When the catalog index is built
    Then catalog construction reports a duplicate key
